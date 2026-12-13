#pragma once

#include "pfs/core/PhaseField.hpp"
#include "pfs/core/Vec3.hpp"

#include <memory>
#include <string_view>

namespace pfs {

/// Estrategia de integracao numerica da EDO  dx/dt = v(x, t).
class Integrator {
public:
    virtual ~Integrator() = default;

    /// Avanca a posicao x do instante t para t + dt.
    [[nodiscard]] virtual Vec3 step(const VectorField& field, const Vec3& x, double t, double dt) const = 0;

    [[nodiscard]] virtual std::string_view name() const noexcept = 0;

    /// Ordem de convergencia global do metodo.
    [[nodiscard]] virtual int order() const noexcept = 0;
};

/// Euler explicito (1a ordem):  x_{n+1} = x_n + dt v(x_n, t_n).
class EulerIntegrator final : public Integrator {
public:
    [[nodiscard]] Vec3 step(const VectorField& field, const Vec3& x, double t, double dt) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "euler"; }
    [[nodiscard]] int order() const noexcept override { return 1; }
};

/// Runge-Kutta classico de 4a ordem.
class RK4Integrator final : public Integrator {
public:
    [[nodiscard]] Vec3 step(const VectorField& field, const Vec3& x, double t, double dt) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "rk4"; }
    [[nodiscard]] int order() const noexcept override { return 4; }
};

/// Fabrica: "euler" ou "rk4". Lanca std::invalid_argument para nomes desconhecidos.
[[nodiscard]] std::unique_ptr<Integrator> makeIntegrator(std::string_view name);

} // namespace pfs
