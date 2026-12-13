// Testes do SimulationEngine: validacao da configuracao, condicoes iniciais,
// invariantes do CSV exportado, reprodutibilidade e contagem de instabilidades.
#undef NDEBUG
#include <cassert>

#include "pfs/core/Integrator.hpp"
#include "pfs/core/PhaseField.hpp"
#include "pfs/sim/SimulationEngine.hpp"

#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using pfs::SimulationConfig;
using pfs::SimulationEngine;
using pfs::Vec3;

namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();
const double kNaN = std::nan("");

SimulationConfig smallConfig() {
    SimulationConfig c;
    c.numParticles = 24;
    c.trailLength = 16;
    c.seed = 11;
    return c;
}

SimulationEngine makeEngine(const SimulationConfig& c) {
    return SimulationEngine(std::make_unique<pfs::CirculatingPhaseField>(), pfs::makeIntegrator("rk4"), c);
}

template <typename F>
bool throwsInvalidArgument(F&& f) {
    try {
        f();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Configuracao invalida deve ser recusada no construtor (nunca UB ou NaN depois).
// ---------------------------------------------------------------------------
void testRejectsInvalidConfig() {
    const std::vector<std::pair<const char*, std::function<void(SimulationConfig&)>>> cases = {
        {"numParticles=0", [](SimulationConfig& c) { c.numParticles = 0; }},
        {"trailLength=1", [](SimulationConfig& c) { c.trailLength = 1; }},
        {"recordEvery=0", [](SimulationConfig& c) { c.recordEvery = 0; }},
        {"dt=0", [](SimulationConfig& c) { c.dt = 0.0; }},
        {"dt<0", [](SimulationConfig& c) { c.dt = -0.01; }},
        {"dt=NaN", [](SimulationConfig& c) { c.dt = kNaN; }},
        {"dt=inf", [](SimulationConfig& c) { c.dt = kInf; }},
        {"minLifetime=0", [](SimulationConfig& c) { c.minLifetime = 0.0; }},
        {"maxLifetime=NaN", [](SimulationConfig& c) { c.maxLifetime = kNaN; }},
        {"maxLifetime=inf", [](SimulationConfig& c) { c.maxLifetime = kInf; }},
        {"max<min lifetime", [](SimulationConfig& c) { c.minLifetime = 5.0; c.maxLifetime = 4.0; }},
        {"spawnRadius=inf", [](SimulationConfig& c) { c.spawnRadius = kInf; }},
        {"spawnHalfHeight=NaN", [](SimulationConfig& c) { c.spawnHalfHeight = kNaN; }},
        {"boundsRadius<0", [](SimulationConfig& c) { c.boundsRadius = -1.0; }},
        {"boundsHalfHeight=NaN", [](SimulationConfig& c) { c.boundsHalfHeight = kNaN; }},
        {"spawn fora dos bounds (raio)", [](SimulationConfig& c) { c.boundsRadius = c.spawnRadius * 0.5; }},
        {"spawn fora dos bounds (altura)", [](SimulationConfig& c) { c.boundsHalfHeight = c.spawnHalfHeight * 0.5; }},
        {"minDensityFraction=NaN", [](SimulationConfig& c) { c.minDensityFraction = kNaN; }},
        {"minDensityFraction<0", [](SimulationConfig& c) { c.minDensityFraction = -0.1; }},
        {"minDensityFraction=1", [](SimulationConfig& c) { c.minDensityFraction = 1.0; }},
    };
    for (const auto& [name, mutate] : cases) {
        SimulationConfig c = smallConfig();
        mutate(c);
        if (!throwsInvalidArgument([&] { (void)makeEngine(c); })) {
            std::cerr << "configuracao invalida aceita: " << name << '\n';
            assert(false);
        }
    }
    assert(throwsInvalidArgument([] {
        SimulationEngine e(nullptr, pfs::makeIntegrator("rk4"), smallConfig());
    }));
    assert(throwsInvalidArgument([] {
        SimulationEngine e(std::make_unique<pfs::CirculatingPhaseField>(), nullptr, smallConfig());
    }));
    // A configuracao padrao e valida.
    (void)makeEngine(SimulationConfig{});
}

void testRejectsInvalidFieldParams() {
    const std::vector<std::pair<const char*, std::function<void(pfs::CirculatingFieldParams&)>>> cases = {
        {"coreRadius=0", [](auto& p) { p.coreRadius = 0.0; }},
        {"axialLength=inf", [](auto& p) { p.axialLength = kInf; }},
        {"amplitude=inf", [](auto& p) { p.amplitude = kInf; }},
        {"amplitude=NaN", [](auto& p) { p.amplitude = kNaN; }},
        {"hbarOverMass=0", [](auto& p) { p.hbarOverMass = 0.0; }},
        {"regularizationFraction=0", [](auto& p) { p.regularizationFraction = 0.0; }},
        {"angularFrequency=NaN", [](auto& p) { p.angularFrequency = kNaN; }},
        {"axialWavenumber=inf", [](auto& p) { p.axialWavenumber = kInf; }},
        {"waveAmplitude=NaN", [](auto& p) { p.waveAmplitude = kNaN; }},
        {"radialWavenumber=inf", [](auto& p) { p.radialWavenumber = kInf; }},
        {"winding=0 com onda azimutal", [](auto& p) { p.winding = 0; }},
    };
    for (const auto& [name, mutate] : cases) {
        pfs::CirculatingFieldParams p;
        mutate(p);
        if (!throwsInvalidArgument([&] { pfs::CirculatingPhaseField f(p); })) {
            std::cerr << "parametro de campo invalido aceito: " << name << '\n';
            assert(false);
        }
    }
    // winding = 0 sem onda azimutal (n = 0 ou eps = 0) e um campo regular: aceito.
    pfs::CirculatingFieldParams ok;
    ok.winding = 0;
    ok.azimuthalMode = 0;
    pfs::CirculatingPhaseField f(ok);
    assert(f.velocity(Vec3{1e-9, 0.0, 0.1}, 0.3).isFinite());
    ok.azimuthalMode = 3;
    ok.waveAmplitude = 0.0;
    pfs::CirculatingPhaseField g(ok);
    assert(g.velocity(Vec3{1e-9, 0.0, 0.1}, 0.3).isFinite());
}

// ---------------------------------------------------------------------------
// Condicoes iniciais.
// ---------------------------------------------------------------------------
void testInitialConditions() {
    const SimulationConfig c = smallConfig();
    const SimulationEngine e = makeEngine(c);
    assert(e.time() == 0.0);
    assert(e.stepCount() == 0);
    assert(e.particles().size() == c.numParticles);
    const double peak = e.field().peakDensity();
    for (const auto& p : e.particles()) {
        assert(p.generation() == 1);
        assert(p.trail().size() == 1);
        assert(p.trail().newest().time == 0.0);
        assert(std::hypot(p.position().x, p.position().y) <= c.spawnRadius);
        assert(std::abs(p.position().z) <= c.spawnHalfHeight);
        assert(p.maxLifetime() >= c.minLifetime && p.maxLifetime() <= c.maxLifetime);
        assert(p.age() >= 0.0 && p.age() <= 0.8 * p.maxLifetime());   // idades escalonadas
        assert(p.density() > 0.0 && p.density() <= peak);
    }
}

// ---------------------------------------------------------------------------
// CSV: o mesmo contrato que web/trails-csv.js exige.
// ---------------------------------------------------------------------------
struct Row {
    std::size_t id, gen, point;
    double t, x, y, z, density;
};

std::vector<Row> parseCsv(const std::string& text, std::string& header) {
    std::istringstream in(text);
    std::getline(in, header);
    std::vector<Row> rows;
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        Row r{};
        char c1, c2, c3, c4, c5, c6, c7;
        ls >> r.id >> c1 >> r.gen >> c2 >> r.point >> c3 >> r.t >> c4 >> r.x >> c5 >> r.y >> c6 >> r.z >> c7 >> r.density;
        assert(ls && c1 == ',' && c7 == ',');
        assert(ls.peek() == std::char_traits<char>::eof());
        rows.push_back(r);
    }
    return rows;
}

void testCsvContract() {
    SimulationConfig c = smallConfig();
    c.trailLength = 12;
    SimulationEngine e = makeEngine(c);
    e.run(300);   // T = 3: varias particulas ja reiniciaram, buffers cheios e parciais

    std::ostringstream os;
    e.writeTrailsCsv(os);
    std::string header;
    const std::vector<Row> rows = parseCsv(os.str(), header);
    assert(header == "particle_id,generation,point,t,x,y,z,density");

    std::size_t expectedRows = 0;
    for (const auto& p : e.particles()) expectedRows += p.trail().size();
    assert(rows.size() == expectedRows);

    std::map<std::size_t, std::vector<Row>> byId;
    for (const Row& r : rows) byId[r.id].push_back(r);
    assert(byId.size() == c.numParticles);

    const double peak = e.field().peakDensity();
    for (const auto& [id, trail] : byId) {
        assert(!trail.empty() && trail.size() <= c.trailLength);
        assert(trail.back().t <= e.time() + 1e-12);
        for (std::size_t k = 0; k < trail.size(); ++k) {
            const Row& r = trail[k];
            assert(r.point == k);                                  // 0..n-1, contiguo, em ordem
            assert(r.gen == trail.front().gen);                    // uma geracao por particula
            assert(std::isfinite(r.x) && std::isfinite(r.y) && std::isfinite(r.z) && std::isfinite(r.t));
            assert(r.density >= 0.0 && r.density <= peak * (1.0 + 1e-6));
            if (k > 0) assert(r.t > trail[k - 1].t);               // tempo estritamente crescente
        }
    }
}

// O tempo e gravado com 15 digitos: t = n*dt volta do CSV sem colapsar valores.
void testCsvTimePrecision() {
    SimulationConfig c = smallConfig();
    c.numParticles = 3;
    c.dt = 0.1234567891234;
    c.minLifetime = 50.0;
    c.maxLifetime = 60.0;
    SimulationEngine e = makeEngine(c);
    e.run(5);
    std::ostringstream os;
    e.writeTrailsCsv(os);
    std::string header;
    for (const Row& r : parseCsv(os.str(), header)) {
        if (r.t == 0.0) continue;
        const double n = std::round(r.t / c.dt);
        assert(std::abs(r.t - n * c.dt) <= 1e-13 * std::abs(r.t));   // com 8 digitos o erro seria ~1e-9
    }
}

// Mesma semente -> mesmo CSV; outra semente -> resultado diferente.
void testReproducibility() {
    auto csvFor = [](std::uint64_t seed) {
        SimulationConfig c = smallConfig();
        c.seed = seed;
        SimulationEngine e = makeEngine(c);
        e.run(150);
        std::ostringstream os;
        e.writeTrailsCsv(os);
        return os.str();
    };
    assert(csvFor(7) == csvFor(7));
    assert(csvFor(7) != csvFor(8));
}

// ---------------------------------------------------------------------------
// Instabilidade numerica: posicao nao finita e contada e a particula reinicia.
// ---------------------------------------------------------------------------
class NaNGradientField final : public pfs::PhaseField {
public:
    [[nodiscard]] std::complex<double> psi(const Vec3&, double) const override { return {1.0, 0.0}; }
    [[nodiscard]] Vec3 phaseGradient(const Vec3&, double) const override { return {kNaN, 0.0, 0.0}; }
    [[nodiscard]] double peakDensity() const noexcept override { return 1.0; }
};

void testNonFiniteResetsAreCounted() {
    SimulationConfig c = smallConfig();
    c.numParticles = 4;
    SimulationEngine e(std::make_unique<NaNGradientField>(), pfs::makeIntegrator("rk4"), c);
    e.run(3);
    const auto s = e.statistics();
    assert(s.nonFiniteResets == c.numParticles * 3);
    for (const auto& p : e.particles()) {
        assert(p.position().isFinite());
    }
}

// Um campo com pico invalido e recusado (a amostragem por rejeicao depende dele).
class BadPeakField final : public pfs::PhaseField {
public:
    [[nodiscard]] std::complex<double> psi(const Vec3&, double) const override { return {1.0, 0.0}; }
    [[nodiscard]] Vec3 phaseGradient(const Vec3&, double) const override { return {}; }
    [[nodiscard]] double peakDensity() const noexcept override { return kInf; }
};

void testRejectsFieldWithInvalidPeak() {
    assert(throwsInvalidArgument([] {
        SimulationEngine e(std::make_unique<BadPeakField>(), pfs::makeIntegrator("euler"), smallConfig());
    }));
}

} // namespace

int main() {
    testRejectsInvalidConfig();
    testRejectsInvalidFieldParams();
    testInitialConditions();
    testCsvContract();
    testCsvTimePrecision();
    testReproducibility();
    testNonFiniteResetsAreCounted();
    testRejectsFieldWithInvalidPeak();
    std::cout << "test_simulation_engine: OK\n";
    return 0;
}
