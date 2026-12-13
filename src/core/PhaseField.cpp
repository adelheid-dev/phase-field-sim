#include "pfs/core/PhaseField.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

namespace pfs {


// PhaseField (implementacoes padrao)


double PhaseField::density(const Vec3& r, double t) const {
    return std::norm(psi(r, t));
}

double PhaseField::phase(const Vec3& r, double t) const {
    return std::arg(psi(r, t));
}

Vec3 PhaseField::current(const Vec3& r, double t) const {
    return (hbarOverMass() * density(r, t)) * phaseGradient(r, t);
}

double PhaseField::regularization() const noexcept {
    return 1e-3 * peakDensity();
}

Vec3 PhaseField::velocity(const Vec3& r, double t) const {
    const double n = density(r, t);
    return current(r, t) / (n + regularization());
}

FieldSample PhaseField::sample(const Vec3& r, double t) const {
    FieldSample s;
    s.psi = psi(r, t);
    s.density = std::norm(s.psi);
    s.phase = std::arg(s.psi);
    s.current = (hbarOverMass() * s.density) * phaseGradient(r, t);
    s.velocity = s.current / (s.density + regularization());
    return s;
}

// CirculatingPhaseField


namespace {
constexpr double kAxisEpsilon = 1e-12;
} // namespace

CirculatingPhaseField::CirculatingPhaseField(CirculatingFieldParams params) : params_(params) {
    const auto fail = [](const char* msg) {
        throw std::invalid_argument(std::string("CirculatingPhaseField: ") + msg);
    };
    // Escalas e normalizacoes: dividem ou multiplicam todas as grandezas.
    const struct { double value; const char* name; } positive[] = {
        {params_.coreRadius, "coreRadius deve ser finito e > 0"},
        {params_.axialLength, "axialLength deve ser finito e > 0"},
        {params_.amplitude, "amplitude deve ser finita e > 0"},
        {params_.hbarOverMass, "hbarOverMass deve ser finito e > 0"},
        {params_.regularizationFraction, "regularizationFraction deve ser finita e > 0"},
    };
    for (const auto& p : positive) {
        if (!(std::isfinite(p.value) && p.value > 0.0)) fail(p.name);
    }
    // Entram na fase e no gradiente: NaN/inf aqui tornaria toda velocidade NaN.
    if (!std::isfinite(params_.axialWavenumber) || !std::isfinite(params_.waveAmplitude)
        || !std::isfinite(params_.radialWavenumber) || !std::isfinite(params_.angularFrequency)) {
        fail("axialWavenumber, waveAmplitude, radialWavenumber e angularFrequency devem ser finitos");
    }
    // Com m = 0 a densidade no eixo e > 0, mas o termo eps*sin(n*theta) deixa a fase
    // indefinida ali: |grad phi| ~ eps*n/rho diverge onde ha materia (|v| ~ 1e5 medido).
    if (params_.winding == 0 && params_.azimuthalMode != 0 && params_.waveAmplitude != 0.0) {
        fail("com winding = 0, azimuthalMode deve ser 0 (fase singular no eixo com |Psi|^2 > 0)");
    }
}

double CirculatingPhaseField::amplitude(double rho, double z) const noexcept {
    const double s = rho / params_.coreRadius;
    double radial = 0.0;
    if (params_.winding == 0) {
        radial = std::exp(-0.5 * s * s);
    } else {
        const double m = std::abs(static_cast<double>(params_.winding));
        // Maximo igual a 1 exatamente em rho = rho0.
        radial = std::pow(s, m) * std::exp(0.5 * m * (1.0 - s * s));
    }
    const double a = z / params_.axialLength;
    return params_.amplitude * radial * std::exp(-0.5 * a * a);
}

double CirculatingPhaseField::wavePhase(double rho, double theta, double t) const noexcept {
    return params_.radialWavenumber * rho
         + static_cast<double>(params_.azimuthalMode) * theta
         - params_.angularFrequency * t;
}

double CirculatingPhaseField::unwrappedPhase(const Vec3& r, double t) const noexcept {
    const double rho = std::hypot(r.x, r.y);
    const double theta = std::atan2(r.y, r.x);
    return static_cast<double>(params_.winding) * theta
         + params_.axialWavenumber * r.z
         + params_.waveAmplitude * std::sin(wavePhase(rho, theta, t));
}

std::complex<double> CirculatingPhaseField::psi(const Vec3& r, double t) const {
    const double rho = std::hypot(r.x, r.y);
    return std::polar(amplitude(rho, r.z), unwrappedPhase(r, t));
}

double CirculatingPhaseField::density(const Vec3& r, double /*t*/) const {
    const double a = amplitude(std::hypot(r.x, r.y), r.z);
    return a * a;
}

double CirculatingPhaseField::peakDensity() const noexcept {
    return params_.amplitude * params_.amplitude;
}

double CirculatingPhaseField::regularization() const noexcept {
    return params_.regularizationFraction * peakDensity();
}

Vec3 CirculatingPhaseField::phaseGradient(const Vec3& r, double t) const {
    const double rho = std::hypot(r.x, r.y);
    if (rho < kAxisEpsilon) {
        // No eixo a direcao azimutal e indefinida; a densidade ali e nula (m != 0).
        return {0.0, 0.0, params_.axialWavenumber};
    }

    const double theta = std::atan2(r.y, r.x);
    const double cosWave = std::cos(wavePhase(rho, theta, t));
    const double eps = params_.waveAmplitude;

    // grad(phi) = d_rho(phi) rho_hat + (1/rho) d_theta(phi) theta_hat + d_z(phi) z_hat
    const double gRho = eps * params_.radialWavenumber * cosWave;
    const double gTheta = (static_cast<double>(params_.winding)
                           + eps * static_cast<double>(params_.azimuthalMode) * cosWave) / rho;

    const double ex = r.x / rho; // rho_hat   = ( cos, sin, 0)
    const double ey = r.y / rho; // theta_hat = (-sin, cos, 0)

    return {gRho * ex - gTheta * ey,
            gRho * ey + gTheta * ex,
            params_.axialWavenumber};
}

FieldSample CirculatingPhaseField::sample(const Vec3& r, double t) const {
    FieldSample s;
    const double rho = std::hypot(r.x, r.y);
    const double a = amplitude(rho, r.z);
    const double phi = unwrappedPhase(r, t);

    s.psi = std::polar(a, phi);
    s.density = a * a;
    s.phase = std::arg(s.psi);
    s.current = (params_.hbarOverMass * s.density) * phaseGradient(r, t);
    s.velocity = s.current / (s.density + regularization());
    return s;
}

} // namespace pfs
