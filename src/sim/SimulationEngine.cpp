#include "pfs/sim/SimulationEngine.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>

namespace pfs {

namespace {

std::ofstream openCsv(const std::filesystem::path& path) {
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path());
    }
    std::ofstream out(path, std::ios::out | std::ios::trunc);
    if (!out) {
        throw std::runtime_error("Nao foi possivel abrir '" + path.string() + "' para escrita");
    }
    out << std::setprecision(8);
    return out;
}

// Escreve um tempo com 15 digitos significativos (digits10 de double). Com a precisao
// geral do CSV (8 digitos), t = n*dt colidiria para n*dt >= 1e6 com dt = 0.01 e o
// parser web (web/trails-csv.js) rejeitaria o arquivo por tempo nao crescente.
struct TimeValue {
    double t;
};
std::ostream& operator<<(std::ostream& os, TimeValue v) {
    const auto old = os.precision(std::numeric_limits<double>::digits10);
    os << v.t;
    os.precision(old);
    return os;
}

void requirePositiveFinite(double value, const char* name) {
    if (!(std::isfinite(value) && value > 0.0)) {
        throw std::invalid_argument(std::string("SimulationEngine: ") + name + " deve ser finito e > 0");
    }
}

void ensureWritten(const std::ofstream& out, const std::filesystem::path& path) {
    if (!out) {
        throw std::runtime_error("Falha ao escrever '" + path.string() + "'");
    }
}

} // namespace

SimulationEngine::SimulationEngine(std::unique_ptr<PhaseField> field,
                                   std::unique_ptr<Integrator> integrator,
                                   SimulationConfig config)
    : field_(std::move(field)),
      integrator_(std::move(integrator)),
      config_(config),
      rng_(config.seed) {
    if (!field_) {
        throw std::invalid_argument("SimulationEngine: campo nulo");
    }
    if (!integrator_) {
        throw std::invalid_argument("SimulationEngine: integrador nulo");
    }
    if (config_.numParticles == 0) {
        throw std::invalid_argument("SimulationEngine: numParticles deve ser > 0");
    }
    // dt infinito passava no teste "> 0" e gerava t = inf no CSV.
    requirePositiveFinite(config_.dt, "dt");
    if (config_.trailLength < 2) {
        throw std::invalid_argument("SimulationEngine: trailLength deve ser >= 2");
    }
    if (config_.recordEvery == 0) {
        throw std::invalid_argument("SimulationEngine: recordEvery deve ser >= 1");
    }
    // std::uniform_real_distribution(a, b) exige a <= b e b - a finito; NaN ou inf
    // aqui e comportamento indefinido (a libstdc++ com asserts aborta).
    requirePositiveFinite(config_.minLifetime, "minLifetime");
    requirePositiveFinite(config_.maxLifetime, "maxLifetime");
    if (config_.maxLifetime < config_.minLifetime) {
        throw std::invalid_argument("SimulationEngine: maxLifetime deve ser >= minLifetime");
    }
    requirePositiveFinite(config_.spawnRadius, "spawnRadius");
    requirePositiveFinite(config_.spawnHalfHeight, "spawnHalfHeight");
    // Limites <= 0 faziam toda particula reiniciar a cada passo; NaN desligava o teste.
    requirePositiveFinite(config_.boundsRadius, "boundsRadius");
    requirePositiveFinite(config_.boundsHalfHeight, "boundsHalfHeight");
    // Condicao inicial consistente: a regiao de nascimento deve caber nos limites, senao
    // as particulas nascidas fora sao recicladas no 1o passo e a amostragem ~ |Psi|^2 e distorcida.
    if (config_.boundsRadius < config_.spawnRadius || config_.boundsHalfHeight < config_.spawnHalfHeight) {
        throw std::invalid_argument("SimulationEngine: a regiao de spawn deve estar contida nos limites (bounds)");
    }
    // densidade <= pico sempre; fracao >= 1 reiniciaria todas as particulas a cada passo.
    if (!(std::isfinite(config_.minDensityFraction) && config_.minDensityFraction >= 0.0
          && config_.minDensityFraction < 1.0)) {
        throw std::invalid_argument("SimulationEngine: minDensityFraction deve estar em [0, 1)");
    }
    // A amostragem por rejeicao compara com o pico; vale para qualquer PhaseField, nao so o circulante.
    requirePositiveFinite(field_->peakDensity(), "peakDensity() do campo");

    particles_.reserve(config_.numParticles);
    for (std::size_t i = 0; i < config_.numParticles; ++i) {
        particles_.emplace_back(static_cast<std::uint32_t>(i), config_.trailLength);
    }
    // Idades iniciais escalonadas: evita que todas expirem no mesmo passo.
    for (auto& p : particles_) {
        respawn(p, true);
    }
    respawnCount_ = 0;
}

Vec3 SimulationEngine::sampleSpawnPosition() {
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    const double peak = field_->peakDensity();
    constexpr int kMaxAttempts = 20000;

    Vec3 best{};
    double bestDensity = -1.0;
    for (int attempt = 0; attempt < kMaxAttempts; ++attempt) {
        // Uniforme no volume do cilindro.
        const double rho = config_.spawnRadius * std::sqrt(unit(rng_));
        const double theta = 2.0 * std::numbers::pi * unit(rng_);
        const double z = config_.spawnHalfHeight * (2.0 * unit(rng_) - 1.0);
        const Vec3 candidate{rho * std::cos(theta), rho * std::sin(theta), z};

        // Rejeicao proporcional a |Psi|^2.
        const double n = field_->density(candidate, time_);
        if (unit(rng_) * peak < n) {
            return candidate;
        }
        if (n > bestDensity) {
            bestDensity = n;
            best = candidate;
        }
    }
    return best;
}

bool SimulationEngine::outOfBounds(const Vec3& p) const noexcept {
    return std::hypot(p.x, p.y) > config_.boundsRadius || std::abs(p.z) > config_.boundsHalfHeight;
}

void SimulationEngine::respawn(Particle& p, bool staggerAge) {
    std::uniform_real_distribution<double> lifeDist(config_.minLifetime, config_.maxLifetime);
    const double lifetime = lifeDist(rng_);
    double initialAge = 0.0;
    if (staggerAge) {
        std::uniform_real_distribution<double> ageDist(0.0, 0.8 * lifetime);
        initialAge = ageDist(rng_);
    }
    const Vec3 pos = sampleSpawnPosition();
    p.respawn(pos, lifetime, field_->density(pos, time_), time_, initialAge);
    ++respawnCount_;
}

void SimulationEngine::step() {
    const double t = time_;
    const double dt = config_.dt;
    // t = n * dt (sem somas sucessivas): evita deriva de arredondamento em execucoes longas.
    const double tNext = static_cast<double>(stepCount_ + 1) * dt;
    const bool record = ((stepCount_ + 1) % config_.recordEvery) == 0;
    const double minDensity = config_.minDensityFraction * field_->peakDensity();

    time_ = tNext;
    ++stepCount_;

    for (auto& p : particles_) {
        const Vec3 next = integrator_->step(*field_, p.position(), t, dt);
        if (!next.isFinite()) {
            ++nonFiniteCount_;   // contado e exposto em statistics(): nao esconder instabilidade
            respawn(p, false);
            continue;
        }
        const FieldSample s = field_->sample(next, tNext);
        p.advance(next, s.velocity, s.density, dt, tNext, record);

        if (p.expired() || s.density < minDensity || outOfBounds(next)) {
            respawn(p, false);
        }
    }
}

void SimulationEngine::run(std::size_t steps, const std::function<void(std::size_t)>& onStep) {
    for (std::size_t i = 0; i < steps; ++i) {
        step();
        if (onStep) {
            onStep(stepCount_);
        }
    }
}

SimulationStats SimulationEngine::statistics() const {
    SimulationStats s;
    s.respawns = respawnCount_;
    s.nonFiniteResets = nonFiniteCount_;
    for (const auto& p : particles_) {
        const double speed = p.velocity().norm();
        s.meanSpeed += speed;
        s.maxSpeed = std::max(s.maxSpeed, speed);
        s.meanDensity += p.density();
    }
    const auto n = static_cast<double>(particles_.size());
    s.meanSpeed /= n;
    s.meanDensity /= n;
    return s;
}

void SimulationEngine::writeTrailsCsv(std::ostream& os) const {
    os << "particle_id,generation,point,t,x,y,z,density\n";
    for (const auto& p : particles_) {
        p.trail().forEach([&](std::size_t i, const TrailPoint& tp) {
            os << p.id() << ',' << p.generation() << ',' << i << ','
               << TimeValue{tp.time} << ','
               << tp.position.x << ',' << tp.position.y << ',' << tp.position.z << ','
               << tp.density << '\n';
        });
    }
}

void SimulationEngine::exportTrailsCsv(const std::filesystem::path& path) const {
    std::ofstream out = openCsv(path);
    writeTrailsCsv(out);
    out.flush();
    ensureWritten(out, path);
}

void SimulationEngine::writeSnapshotHeader(std::ostream& os) {
    os << "step,t,particle_id,generation,x,y,z,vx,vy,vz,speed,density,age,alpha\n";
}

void SimulationEngine::appendSnapshot(std::ostream& os) const {
    for (const auto& p : particles_) {
        const Vec3& x = p.position();
        const Vec3& v = p.velocity();
        os << stepCount_ << ',' << TimeValue{time_} << ',' << p.id() << ',' << p.generation() << ','
           << x.x << ',' << x.y << ',' << x.z << ','
           << v.x << ',' << v.y << ',' << v.z << ',' << v.norm() << ','
           << p.density() << ',' << p.age() << ',' << p.fade() << '\n';
    }
}

void SimulationEngine::exportSnapshotCsv(const std::filesystem::path& path) const {
    std::ofstream out = openCsv(path);
    writeSnapshotHeader(out);
    appendSnapshot(out);
    out.flush();
    ensureWritten(out, path);
}

} // namespace pfs
