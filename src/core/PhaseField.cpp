#include "pfs/core/PhaseField.hpp"

#include <cmath>
#include <stdexcept>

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
    if (!(params_.coreRadius > 0.0)) {
        throw std::invalid_argument("CirculatingPhaseField: coreRadius deve ser > 0");
    }
    if (!(params_.axialLength > 0.0)) {
        throw std::invalid_argument("CirculatingPhaseField: axialLength deve ser > 0");
    }
    if (!(params_.amplitude > 0.0)) {
        throw std::invalid_argument("CirculatingPhaseField: amplitude deve ser > 0");
    }
    if (!(params_.regularizationFraction > 0.0)) {
        throw std::invalid_argument("CirculatingPhaseField: regularizationFraction deve ser > 0");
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
