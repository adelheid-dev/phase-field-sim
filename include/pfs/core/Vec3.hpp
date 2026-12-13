#pragma once

#include <cmath>
#include <ostream>

namespace pfs {

/// Vetor 3D em precisao dupla. Todas as operacoes algebricas sao constexpr;
/// apenas norma/normalizacao dependem de std::sqrt (nao-constexpr em C++20).
struct Vec3 {
    double x{0.0};
    double y{0.0};
    double z{0.0};

    constexpr Vec3() noexcept = default;
    constexpr Vec3(double xv, double yv, double zv) noexcept : x(xv), y(yv), z(zv) {}

    // --- atribuicao composta -------------------------------------------------
    constexpr Vec3& operator+=(const Vec3& o) noexcept { x += o.x; y += o.y; z += o.z; return *this; }
    constexpr Vec3& operator-=(const Vec3& o) noexcept { x -= o.x; y -= o.y; z -= o.z; return *this; }
    constexpr Vec3& operator*=(double s) noexcept { x *= s; y *= s; z *= s; return *this; }
    constexpr Vec3& operator/=(double s) noexcept { x /= s; y /= s; z /= s; return *this; }

    [[nodiscard]] constexpr Vec3 operator-() const noexcept { return {-x, -y, -z}; }

    // --- produtos ------------------------------------------------------------
    [[nodiscard]] constexpr double dot(const Vec3& o) const noexcept {
        return x * o.x + y * o.y + z * o.z;
    }

    [[nodiscard]] constexpr Vec3 cross(const Vec3& o) const noexcept {
        return {y * o.z - z * o.y,
                z * o.x - x * o.z,
                x * o.y - y * o.x};
    }

    // --- normas --------------------------------------------------------------
    [[nodiscard]] constexpr double normSquared() const noexcept { return dot(*this); }

    [[nodiscard]] double norm() const noexcept { return std::sqrt(normSquared()); }

    /// Retorna o vetor unitario; o vetor nulo e retornado inalterado.
    [[nodiscard]] Vec3 normalized() const noexcept {
        const double n = norm();
        if (n <= 0.0) {
            return {};
        }
        return {x / n, y / n, z / n};
    }

    [[nodiscard]] bool isFinite() const noexcept {
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
    }

    [[nodiscard]] constexpr bool operator==(const Vec3&) const noexcept = default;

    // --- constantes ----------------------------------------------------------
    [[nodiscard]] static constexpr Vec3 zero() noexcept { return {0.0, 0.0, 0.0}; }
    [[nodiscard]] static constexpr Vec3 unitX() noexcept { return {1.0, 0.0, 0.0}; }
    [[nodiscard]] static constexpr Vec3 unitY() noexcept { return {0.0, 1.0, 0.0}; }
    [[nodiscard]] static constexpr Vec3 unitZ() noexcept { return {0.0, 0.0, 1.0}; }
};

// --- operadores livres --------------------------------------------------------
[[nodiscard]] constexpr Vec3 operator+(Vec3 a, const Vec3& b) noexcept { return a += b; }
[[nodiscard]] constexpr Vec3 operator-(Vec3 a, const Vec3& b) noexcept { return a -= b; }
[[nodiscard]] constexpr Vec3 operator*(Vec3 a, double s) noexcept { return a *= s; }
[[nodiscard]] constexpr Vec3 operator*(double s, Vec3 a) noexcept { return a *= s; }
[[nodiscard]] constexpr Vec3 operator/(Vec3 a, double s) noexcept { return a /= s; }

[[nodiscard]] constexpr double dot(const Vec3& a, const Vec3& b) noexcept { return a.dot(b); }
[[nodiscard]] constexpr Vec3 cross(const Vec3& a, const Vec3& b) noexcept { return a.cross(b); }
[[nodiscard]] inline double norm(const Vec3& v) noexcept { return v.norm(); }
[[nodiscard]] inline Vec3 normalize(const Vec3& v) noexcept { return v.normalized(); }
[[nodiscard]] inline double distance(const Vec3& a, const Vec3& b) noexcept { return (a - b).norm(); }

/// Comparacao com tolerancia absoluta componente a componente.
[[nodiscard]] inline bool approxEqual(const Vec3& a, const Vec3& b, double tol = 1e-12) noexcept {
    return std::abs(a.x - b.x) <= tol && std::abs(a.y - b.y) <= tol && std::abs(a.z - b.z) <= tol;
}

inline std::ostream& operator<<(std::ostream& os, const Vec3& v) {
    return os << '(' << v.x << ", " << v.y << ", " << v.z << ')';
}

} // namespace pfs
