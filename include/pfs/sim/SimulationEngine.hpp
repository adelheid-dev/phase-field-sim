#pragma once

#include "pfs/core/Integrator.hpp"
#include "pfs/core/PhaseField.hpp"
#include "pfs/sim/Particle.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <ostream>
#include <random>
#include <vector>

namespace pfs {

struct SimulationConfig {
    std::size_t numParticles{600};
    std::size_t trailLength{240};      ///< pontos por trilha (capacidade do buffer)
    std::size_t recordEvery{1};        ///< grava um ponto de trilha a cada N passos
    double dt{0.01};
    double minLifetime{4.0};
    double maxLifetime{9.0};
    double spawnRadius{2.2};           ///< cilindro de amostragem inicial
    double spawnHalfHeight{2.5};
    double boundsRadius{3.5};          ///< particulas fora deste cilindro reiniciam
    double boundsHalfHeight{4.0};
    double minDensityFraction{1e-3};   ///< reinicia se |Psi|^2 < fracao * pico
    std::uint64_t seed{42};
};

struct SimulationStats {
    double meanSpeed{0.0};
    double maxSpeed{0.0};
    double meanDensity{0.0};
    std::size_t respawns{0};
    std::size_t nonFiniteResets{0};   ///< reinicios causados por posicao NaN/inf apos a integracao
};

/// Gerencia particulas, tempo e passos numericos; exporta CSV.
class SimulationEngine {
public:
    SimulationEngine(std::unique_ptr<PhaseField> field,
                     std::unique_ptr<Integrator> integrator,
                     SimulationConfig config);

    /// Executa um passo de tempo dt para todas as particulas.
    void step();

    /// Executa `steps` passos; o callback (opcional) recebe o indice global do passo.
    void run(std::size_t steps, const std::function<void(std::size_t)>& onStep = {});

    [[nodiscard]] double time() const noexcept { return time_; }
    [[nodiscard]] std::size_t stepCount() const noexcept { return stepCount_; }
    [[nodiscard]] const std::vector<Particle>& particles() const noexcept { return particles_; }
    [[nodiscard]] const PhaseField& field() const noexcept { return *field_; }
    [[nodiscard]] const Integrator& integrator() const noexcept { return *integrator_; }
    [[nodiscard]] const SimulationConfig& config() const noexcept { return config_; }
    [[nodiscard]] SimulationStats statistics() const;

    /// Todas as trilhas atuais: particle_id,generation,point,t,x,y,z,density
    void exportTrailsCsv(const std::filesystem::path& path) const;
    void writeTrailsCsv(std::ostream& os) const;

    /// Estado instantaneo das particulas.
    void exportSnapshotCsv(const std::filesystem::path& path) const;
    static void writeSnapshotHeader(std::ostream& os);
    void appendSnapshot(std::ostream& os) const;

private:
    [[nodiscard]] Vec3 sampleSpawnPosition();
    [[nodiscard]] bool outOfBounds(const Vec3& p) const noexcept;
    void respawn(Particle& p, bool staggerAge);

    std::unique_ptr<PhaseField> field_;
    std::unique_ptr<Integrator> integrator_;
    SimulationConfig config_;
    std::vector<Particle> particles_;
    std::mt19937_64 rng_;
    double time_{0.0};
    std::size_t stepCount_{0};
    std::size_t respawnCount_{0};
    std::size_t nonFiniteCount_{0};
};

} // namespace pfs
