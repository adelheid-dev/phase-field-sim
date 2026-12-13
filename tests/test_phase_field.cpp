#undef NDEBUG
#include <cassert>

#include "pfs/core/Integrator.hpp"
#include "pfs/core/PhaseField.hpp"
#include "pfs/sim/SimulationEngine.hpp"

#include <cmath>
#include <complex>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

using pfs::Vec3;

namespace {

bool near(double a, double b, double tol) { return std::abs(a - b) <= tol; }

void testDensityAndPeak() {
    const pfs::CirculatingPhaseField f;
    const auto& p = f.params();
    // Densidade maxima = A0^2 exatamente no anel rho = rho0, z = 0.
    const Vec3 ring{p.coreRadius, 0.0, 0.0};
    assert(near(f.density(ring, 0.0), f.peakDensity(), 1e-12));
    assert(near(std::norm(f.psi(ring, 0.7)), f.peakDensity(), 1e-12));
    // Nucleo do vortice: densidade nula no eixo.
    assert(f.density(Vec3{0.0, 0.0, 0.3}, 0.0) < 1e-20);
    // Decaimento longe do anel.
    assert(f.density(Vec3{6.0, 0.0, 0.0}, 0.0) < 1e-6);
}

void testGradientMatchesFiniteDifference() {
    const pfs::CirculatingPhaseField f;
    const double h = 1e-5;
    const double t = 0.37;
    const Vec3 points[] = {{1.0, 0.3, 0.2}, {-0.6, 0.9, -0.4}, {0.2, -1.3, 0.8}};
    for (const Vec3& r : points) {
        const Vec3 g = f.phaseGradient(r, t);
        // d(phi)/dx = arg(Psi(r+h)/Psi(r-h)) / 2h  (robusto a cortes de ramo)
        auto d = [&](const Vec3& e) {
            return std::arg(f.psi(r + h * e, t) / f.psi(r - h * e, t)) / (2.0 * h);
        };
        assert(near(g.x, d(Vec3::unitX()), 1e-6));
        assert(near(g.y, d(Vec3::unitY()), 1e-6));
        assert(near(g.z, d(Vec3::unitZ()), 1e-6));
    }
}

void testCurrentAndVelocity() {
    const pfs::CirculatingPhaseField f;
    const Vec3 r{0.8, -0.5, 0.1};
    const double t = 1.2;
    const pfs::FieldSample s = f.sample(r, t);
    const Vec3 expectedJ = (f.hbarOverMass() * f.density(r, t)) * f.phaseGradient(r, t);
    assert(pfs::approxEqual(s.current, expectedJ, 1e-12));
    assert(pfs::approxEqual(s.velocity, f.velocity(r, t), 1e-12));
    assert(near(s.density, f.density(r, t), 1e-14));
    // Circulacao no sentido de m > 0 (anti-horario visto de +z) no anel.
    const Vec3 vRing = f.velocity(Vec3{1.0, 0.0, 0.0}, 0.0);
    assert(vRing.y > 0.0);
    // Velocidade finita no eixo do vortice (regularizacao).
    assert(f.velocity(Vec3{0.0, 0.0, 0.0}, 0.0).isFinite());
    assert(f.velocity(Vec3{1e-9, 0.0, 0.0}, 0.0).isFinite());
}

// Vortice puro (kz = 0, eps = 0): J = n(rho,z) * (m/rho) theta_hat tem divergencia nula
// (dn/dtheta = 0 e laplaciano de m*theta = 0). Confere current() e phaseGradient() juntos.
void testPureVortexCurrentIsDivergenceFree() {
    pfs::CirculatingFieldParams p;
    p.axialWavenumber = 0.0;
    p.waveAmplitude = 0.0;
    const pfs::CirculatingPhaseField f(p);
    const double h = 1e-4;
    const Vec3 points[] = {{1.0, 0.0, 0.5}, {0.7, 0.6, -0.4}, {-1.3, -0.2, 0.1}};
    for (const Vec3& r : points) {
        auto J = [&](const Vec3& q) { return f.current(q, 0.3); };
        const double div = (J(r + h * Vec3::unitX()).x - J(r - h * Vec3::unitX()).x
                          + J(r + h * Vec3::unitY()).y - J(r - h * Vec3::unitY()).y
                          + J(r + h * Vec3::unitZ()).z - J(r - h * Vec3::unitZ()).z) / (2.0 * h);
        assert(std::abs(div) < 1e-6);
    }
}

// Convergencia no campo real do simulador (nao so na rotacao rigida de test_integrator):
// trajetoria de T = 2 a partir de (1, 0, 0.2), referencia RK4 com dt = 1e-4.
void testRK4ConvergenceOnCirculatingField() {
    const pfs::CirculatingPhaseField f;
    const pfs::RK4Integrator rk4;
    const pfs::EulerIntegrator euler;
    const Vec3 x0{1.0, 0.0, 0.2};
    const double T = 2.0;
    auto integrate = [&](const pfs::Integrator& in, int n) {
        Vec3 x = x0;
        const double dt = T / n;
        for (int k = 0; k < n; ++k) x = in.step(f, x, k * dt, dt);
        return x;
    };
    const Vec3 ref = integrate(rk4, 20000);
    const double e100 = pfs::distance(integrate(rk4, 100), ref);
    const double e200 = pfs::distance(integrate(rk4, 200), ref);
    const double order = std::log2(e100 / e200);
    assert(order > 3.8 && order < 4.2);
    assert(e200 < 1e-6);                                       // dt = 0.01 (padrao do simulador)
    const double eEuler = pfs::distance(integrate(euler, 200), ref);
    assert(eEuler > 1e4 * e200);                               // Euler no mesmo dt: ordens de grandeza pior
    std::cout << "  campo real, dt=0.01: erro RK4=" << e200 << " (ordem " << order
              << "), erro Euler=" << eEuler << '\n';
}

void testEngineSmoke() {
    pfs::SimulationConfig cfg;
    cfg.numParticles = 32;
    cfg.trailLength = 16;
    cfg.seed = 7;
    pfs::SimulationEngine engine(std::make_unique<pfs::CirculatingPhaseField>(),
                                 pfs::makeIntegrator("rk4"), cfg);
    engine.run(100);
    assert(engine.stepCount() == 100);
    assert(near(engine.time(), 1.0, 1e-9));
    for (const auto& p : engine.particles()) {
        assert(p.position().isFinite());
        assert(p.trail().size() <= cfg.trailLength);
        assert(p.trail().capacity() == cfg.trailLength);
        const double a = p.fade();
        assert(a >= 0.0 && a <= 1.0);
    }
    std::ostringstream os;
    engine.writeTrailsCsv(os);
    const std::string csv = os.str();
    assert(csv.rfind("particle_id,generation,point,t,x,y,z,density\n", 0) == 0);
}

} // namespace

int main() {
    testDensityAndPeak();
    testGradientMatchesFiniteDifference();
    testCurrentAndVelocity();
    testPureVortexCurrentIsDivergenceFree();
    testRK4ConvergenceOnCirculatingField();
    testEngineSmoke();
    std::cout << "test_phase_field: OK\n";
    return 0;
}
