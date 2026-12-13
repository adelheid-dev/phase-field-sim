#undef NDEBUG
#include <cassert>

#include "pfs/core/Integrator.hpp"

#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

using pfs::Vec3;

namespace {

/// Rotacao rigida: v = w z_hat x r. Solucao exata: circulo de raio |r0|.
class RotationField final : public pfs::VectorField {
public:
    explicit RotationField(double omega) : omega_(omega) {}
    [[nodiscard]] Vec3 velocity(const Vec3& r, double /*t*/) const override {
        return omega_ * pfs::cross(Vec3::unitZ(), r);
    }

private:
    double omega_;
};

/// Campo dependente do tempo: v = (cos t, -sin t, 1). Solucao: (sin t, cos t - 1, t).
class TimeDependentField final : public pfs::VectorField {
public:
    [[nodiscard]] Vec3 velocity(const Vec3& /*r*/, double t) const override {
        return {std::cos(t), -std::sin(t), 1.0};
    }
};

/// Decaimento exponencial: v = -lambda r. Solucao: r0 e^{-lambda t}.
class DecayField final : public pfs::VectorField {
public:
    explicit DecayField(double lambda) : lambda_(lambda) {}
    [[nodiscard]] Vec3 velocity(const Vec3& r, double /*t*/) const override { return -lambda_ * r; }

private:
    double lambda_;
};

Vec3 integrate(const pfs::Integrator& integ, const pfs::VectorField& f, Vec3 x, double tEnd, int steps) {
    const double dt = tEnd / steps;
    double t = 0.0;
    for (int i = 0; i < steps; ++i) {
        x = integ.step(f, x, t, dt);
        t += dt;
    }
    return x;
}

void testRK4Rotation() {
    const pfs::RK4Integrator rk4;
    const RotationField field(1.0);
    const Vec3 x0{1.0, 0.0, 0.5};
    const double period = 2.0 * std::numbers::pi;

    const Vec3 x = integrate(rk4, field, x0, period, 1000);
    const double err = pfs::distance(x, x0);
    assert(err < 1e-10);
    // Conserva o raio e a componente z.
    assert(std::abs(std::hypot(x.x, x.y) - 1.0) < 1e-10);
    assert(std::abs(x.z - 0.5) < 1e-14);
    std::cout << "  RK4 rotacao (1000 passos): erro = " << err << '\n';
}

void testRK4ConvergenceOrder() {
    const pfs::RK4Integrator rk4;
    const RotationField field(1.0);
    const Vec3 x0{1.0, 0.0, 0.0};
    const double T = 2.0 * std::numbers::pi;

    const double e1 = pfs::distance(integrate(rk4, field, x0, T, 50), x0);
    const double e2 = pfs::distance(integrate(rk4, field, x0, T, 100), x0);
    const double e3 = pfs::distance(integrate(rk4, field, x0, T, 200), x0);
    const double p12 = std::log2(e1 / e2);
    const double p23 = std::log2(e2 / e3);
    std::cout << "  RK4 ordem observada: " << p12 << ", " << p23 << '\n';
    assert(p12 > 3.7 && p12 < 4.3);
    assert(p23 > 3.7 && p23 < 4.3);
}

void testEulerConvergenceOrder() {
    const pfs::EulerIntegrator euler;
    const DecayField field(1.0);
    const Vec3 x0{1.0, 2.0, -1.0};
    const Vec3 exact = x0 * std::exp(-1.0);

    const double e1 = pfs::distance(integrate(euler, field, x0, 1.0, 1000), exact);
    const double e2 = pfs::distance(integrate(euler, field, x0, 1.0, 2000), exact);
    const double p = std::log2(e1 / e2);
    std::cout << "  Euler ordem observada: " << p << '\n';
    assert(p > 0.9 && p < 1.1);
}

void testTimeDependent() {
    const pfs::RK4Integrator rk4;
    const pfs::EulerIntegrator euler;
    const TimeDependentField field;
    const double T = 3.0;
    const Vec3 exact{std::sin(T), std::cos(T) - 1.0, T};

    const double eRK4 = pfs::distance(integrate(rk4, field, Vec3::zero(), T, 300), exact);
    const double eEuler = pfs::distance(integrate(euler, field, Vec3::zero(), T, 300), exact);
    std::cout << "  campo v(t): erro RK4 = " << eRK4 << ", erro Euler = " << eEuler << '\n';
    assert(eRK4 < 1e-10);
    assert(eRK4 < 1e-6 * eEuler);
}

void testFactory() {
    assert(pfs::makeIntegrator("rk4")->order() == 4);
    assert(pfs::makeIntegrator("euler")->order() == 1);
    assert(pfs::makeIntegrator("rk4")->name() == "rk4");
    bool threw = false;
    try {
        (void)pfs::makeIntegrator("leapfrog");
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    assert(threw);
}

} // namespace

int main() {
    testRK4Rotation();
    testRK4ConvergenceOrder();
    testEulerConvergenceOrder();
    testTimeDependent();
    testFactory();
    std::cout << "test_integrator: OK\n";
    return 0;
}
