#include "pfs/core/Integrator.hpp"

#include <stdexcept>
#include <string>

namespace pfs {

Vec3 EulerIntegrator::step(const VectorField& field, const Vec3& x, double t, double dt) const {
    return x + dt * field.velocity(x, t);
}

Vec3 RK4Integrator::step(const VectorField& field, const Vec3& x, double t, double dt) const {
    const double h = 0.5 * dt;
    const Vec3 k1 = field.velocity(x, t);
    const Vec3 k2 = field.velocity(x + h * k1, t + h);
    const Vec3 k3 = field.velocity(x + h * k2, t + h);
    const Vec3 k4 = field.velocity(x + dt * k3, t + dt);
    return x + (dt / 6.0) * (k1 + 2.0 * k2 + 2.0 * k3 + k4);
}

std::unique_ptr<Integrator> makeIntegrator(std::string_view name) {
    if (name == "euler") {
        return std::make_unique<EulerIntegrator>();
    }
    if (name == "rk4") {
        return std::make_unique<RK4Integrator>();
    }
    throw std::invalid_argument("Integrador desconhecido: '" + std::string(name) + "' (use euler|rk4)");
}

} // namespace pfs
