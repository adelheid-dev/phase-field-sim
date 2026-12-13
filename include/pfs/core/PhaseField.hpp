#pragma once

#include "pfs/core/Vec3.hpp"

#include <complex>

namespace pfs {

/// Campo vetorial generico v(r, t). Integradores dependem apenas desta interface.
class VectorField {
public:
    virtual ~VectorField() = default;
    [[nodiscard]] virtual Vec3 velocity(const Vec3& r, double t) const = 0;
};

/// Amostra completa do campo em um ponto (evita recomputar termos caros).
struct FieldSample {
    std::complex<double> psi{};
    double density{0.0};   ///< |Psi|^2
    double phase{0.0};     ///< arg(Psi) em (-pi, pi]
    Vec3 current{};        ///< J = (hbar/M) |Psi|^2 grad(phi)
    Vec3 velocity{};       ///< v = J / (|Psi|^2 + delta)
};

/// Interface base de um campo de fase complexo Psi(r, t) = A(r, t) e^{i phi(r, t)}.
class PhaseField : public VectorField {
public:
    [[nodiscard]] virtual std::complex<double> psi(const Vec3& r, double t) const = 0;

    /// Gradiente analitico da fase (continua, sem cortes de ramo).
    [[nodiscard]] virtual Vec3 phaseGradient(const Vec3& r, double t) const = 0;

    /// Maximo global de |Psi|^2 (usado na amostragem por rejeicao).
    [[nodiscard]] virtual double peakDensity() const noexcept = 0;

    [[nodiscard]] virtual double density(const Vec3& r, double t) const;
    [[nodiscard]] virtual double phase(const Vec3& r, double t) const;
    [[nodiscard]] virtual Vec3 current(const Vec3& r, double t) const;
    [[nodiscard]] virtual double hbarOverMass() const noexcept { return 1.0; }

    /// Regularizacao delta da velocidade v = J / (|Psi|^2 + delta).
    [[nodiscard]] virtual double regularization() const noexcept;

    [[nodiscard]] Vec3 velocity(const Vec3& r, double t) const override;

    [[nodiscard]] virtual FieldSample sample(const Vec3& r, double t) const;
};

/// Parametros do campo circulante (unidades adimensionais).
struct CirculatingFieldParams {
    double amplitude{1.0};          ///< A0
    double coreRadius{1.0};         ///< rho0: raio do anel de densidade maxima
    double axialLength{1.4};        ///< Lz: envelope gaussiano em z
    int winding{2};                 ///< m: carga topologica do vortice (enrolamento da fase)
    double axialWavenumber{0.35};    ///< kz: torcao helicoidal
    double waveAmplitude{0.15};     ///< epsilon: amplitude da onda de fase circulante
    double radialWavenumber{3.0};   ///< kr
    int azimuthalMode{3};           ///< n: numero de bracos da onda
    double angularFrequency{1.5};   ///< omega
    double hbarOverMass{1.0};       ///< hbar / M
    double regularizationFraction{2e-2}; ///< delta = fracao * pico de densidade
};

/// Campo de fase 3D com vortice central de carga m e onda espiral circulante:
///
///   A(rho, z)   = A0 (rho/rho0)^|m| exp(|m|/2 (1 - rho^2/rho0^2)) exp(-z^2 / (2 Lz^2))
///   phi(r, t)   = m theta + kz z + eps sin(kr rho + n theta - omega t)
///   Psi         = A e^{i phi},   J = (hbar/M) |Psi|^2 grad(phi)
class CirculatingPhaseField final : public PhaseField {
public:
    explicit CirculatingPhaseField(CirculatingFieldParams params = {});

    [[nodiscard]] std::complex<double> psi(const Vec3& r, double t) const override;
    [[nodiscard]] Vec3 phaseGradient(const Vec3& r, double t) const override;
    [[nodiscard]] double peakDensity() const noexcept override;
    [[nodiscard]] double density(const Vec3& r, double t) const override;
    [[nodiscard]] double hbarOverMass() const noexcept override { return params_.hbarOverMass; }
    [[nodiscard]] double regularization() const noexcept override;
    [[nodiscard]] FieldSample sample(const Vec3& r, double t) const override;

    [[nodiscard]] const CirculatingFieldParams& params() const noexcept { return params_; }

    /// Fase "desenrolada" (nao reduzida a (-pi, pi]).
    [[nodiscard]] double unwrappedPhase(const Vec3& r, double t) const noexcept;

private:
    [[nodiscard]] double amplitude(double rho, double z) const noexcept;
    [[nodiscard]] double wavePhase(double rho, double theta, double t) const noexcept;

    CirculatingFieldParams params_;
};

} // namespace pfs
