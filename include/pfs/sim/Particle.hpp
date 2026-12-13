#pragma once

#include "pfs/core/Vec3.hpp"
#include "pfs/sim/TrailBuffer.hpp"

#include <cstddef>
#include <cstdint>

namespace pfs {

/// Particula tracadora advectada pelo campo de velocidade.
class Particle {
public:
    Particle(std::uint32_t id, std::size_t trailCapacity);

    /// Reinicia a particula em uma nova posicao. A trilha e limpa (sem realocar)
    /// e a idade parte de initialAge; o fade-in em fade() torna a transicao suave.
    void respawn(const Vec3& position, double lifetime, double density, double time, double initialAge = 0.0);

    /// Aplica o resultado de um passo de integracao.
    void advance(const Vec3& position, const Vec3& velocity, double density,
                 double dt, double time, bool recordTrail);

    [[nodiscard]] bool expired() const noexcept { return age_ >= maxLifetime_; }

    /// Peso de opacidade em [0, 1]: smoothstep de entrada e saida ao longo da vida.
    [[nodiscard]] double fade(double edgeFraction = 0.15) const noexcept;

    [[nodiscard]] std::uint32_t id() const noexcept { return id_; }
    [[nodiscard]] std::uint32_t generation() const noexcept { return generation_; }
    [[nodiscard]] const Vec3& position() const noexcept { return position_; }
    [[nodiscard]] const Vec3& velocity() const noexcept { return velocity_; }
    [[nodiscard]] double age() const noexcept { return age_; }
    [[nodiscard]] double maxLifetime() const noexcept { return maxLifetime_; }
    [[nodiscard]] double density() const noexcept { return density_; }
    [[nodiscard]] const TrailBuffer& trail() const noexcept { return trail_; }

private:
    std::uint32_t id_;
    std::uint32_t generation_{0};
    Vec3 position_{};
    Vec3 velocity_{};
    double age_{0.0};
    double maxLifetime_{0.0};
    double density_{0.0};
    TrailBuffer trail_;
};

} // namespace pfs
