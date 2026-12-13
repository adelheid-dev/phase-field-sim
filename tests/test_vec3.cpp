// Garante que assert() fique ativo mesmo em builds Release.
#undef NDEBUG
#include <cassert>

#include "pfs/core/Vec3.hpp"

#include <cmath>
#include <iostream>
#include <sstream>

using pfs::Vec3;

namespace {

bool near(double a, double b, double tol = 1e-12) { return std::abs(a - b) <= tol; }

// Verificacoes em tempo de compilacao (constexpr).
constexpr Vec3 kA{1.0, 2.0, 3.0};
constexpr Vec3 kB{4.0, -5.0, 6.0};
static_assert(kA + kB == Vec3{5.0, -3.0, 9.0});
static_assert(kA - kB == Vec3{-3.0, 7.0, -3.0});
static_assert(kA * 2.0 == Vec3{2.0, 4.0, 6.0});
static_assert(2.0 * kA == Vec3{2.0, 4.0, 6.0});
static_assert(kA / 2.0 == Vec3{0.5, 1.0, 1.5});
static_assert(-kA == Vec3{-1.0, -2.0, -3.0});
static_assert(kA.dot(kB) == 4.0 - 10.0 + 18.0);
static_assert(pfs::cross(Vec3::unitX(), Vec3::unitY()) == Vec3::unitZ());
static_assert(kA.normSquared() == 14.0);

void testArithmetic() {
    Vec3 v{1.0, 1.0, 1.0};
    v += Vec3{1.0, 2.0, 3.0};
    assert(v == (Vec3{2.0, 3.0, 4.0}));
    v -= Vec3{1.0, 1.0, 1.0};
    assert(v == (Vec3{1.0, 2.0, 3.0}));
    v *= 3.0;
    assert(v == (Vec3{3.0, 6.0, 9.0}));
    v /= 3.0;
    assert(v == (Vec3{1.0, 2.0, 3.0}));
}

void testProducts() {
    const Vec3 a{1.0, 2.0, 3.0};
    const Vec3 b{4.0, -5.0, 6.0};
    assert(near(pfs::dot(a, b), 12.0));

    const Vec3 c = pfs::cross(a, b);
    assert(approxEqual(c, Vec3{27.0, 6.0, -13.0}));
    // O produto vetorial e ortogonal aos dois operandos.
    assert(near(c.dot(a), 0.0));
    assert(near(c.dot(b), 0.0));
    // Anticomutatividade.
    assert(approxEqual(pfs::cross(b, a), -c));
    // Base canonica ciclica.
    assert(pfs::cross(Vec3::unitY(), Vec3::unitZ()) == Vec3::unitX());
    assert(pfs::cross(Vec3::unitZ(), Vec3::unitX()) == Vec3::unitY());
}

void testNorms() {
    const Vec3 v{3.0, 4.0, 12.0};
    assert(near(v.norm(), 13.0));
    assert(near(pfs::norm(v), 13.0));

    const Vec3 u = v.normalized();
    assert(near(u.norm(), 1.0));
    assert(approxEqual(u, Vec3{3.0 / 13.0, 4.0 / 13.0, 12.0 / 13.0}));

    // Normalizar o vetor nulo nao gera NaN.
    const Vec3 z = Vec3::zero().normalized();
    assert(z == Vec3::zero());
    assert(z.isFinite());

    assert(near(pfs::distance(Vec3{1.0, 1.0, 1.0}, Vec3{1.0, 1.0, 3.0}), 2.0));
    assert(!(Vec3{std::nan(""), 0.0, 0.0}.isFinite()));
}

void testStream() {
    std::ostringstream os;
    os << Vec3{1.0, 2.5, -3.0};
    assert(os.str() == "(1, 2.5, -3)");
}

} // namespace

int main() {
    testArithmetic();
    testProducts();
    testNorms();
    testStream();
    std::cout << "test_vec3: OK\n";
    return 0;
}
