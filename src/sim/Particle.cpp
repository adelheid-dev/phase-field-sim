#include "pfs/sim/Particle.hpp"

#include <algorithm>

namespace pfs {

namespace {
[[nodiscard]] double smoothstep(double edge0, double edge1, double x) noexcept {
    if (edge1 <= edge0) {
        return x >= edge1 ? 1.0 : 0.0;
    }
    const double s = std::clamp((x - edge0) / (edge1 - edge0), 0.0, 1.0);
    return s * s * (3.0 - 2.0 * s);
}
} // namespace

Particle::Particle(std::uint32_t id, std::size_t trailCapacity) : id_(id), trail_(trailCapacity) {}

void Particle::respawn(const Vec3& position, double lifetime, double density, double time, double initialAge) {
    position_ = position;
    velocity_ = Vec3::zero();
    maxLifetime_ = lifetime;
    age_ = std::clamp(initialAge, 0.0, lifetime);
    density_ = density;
    trail_.clear();
    trail_.push({position, density, time});
    ++generation_;
}

void Particle::advance(const Vec3& position, const Vec3& velocity, double density,
                       double dt, double time, bool recordTrail) {
    position_ = position;
    velocity_ = velocity;
    density_ = density;
    age_ += dt;
    if (recordTrail) {
        trail_.push({position, density, time});
    }
}

double Particle::fade(double edgeFraction) const noexcept {
    if (maxLifetime_ <= 0.0) {
        return 0.0;
    }
    const double edge = std::clamp(edgeFraction, 0.0, 0.5) * maxLifetime_;
    const double fadeIn = smoothstep(0.0, edge, age_);
    const double fadeOut = smoothstep(0.0, edge, maxLifetime_ - age_);
    return std::min(fadeIn, fadeOut);
}

} // namespace pfs
