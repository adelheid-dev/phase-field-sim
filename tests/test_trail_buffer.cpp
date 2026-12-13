#undef NDEBUG
#include <cassert>

#include "pfs/sim/TrailBuffer.hpp"

#include <cstddef>
#include <iostream>
#include <stdexcept>

using pfs::TrailBuffer;
using pfs::TrailPoint;
using pfs::Vec3;

namespace {

TrailPoint pt(double k) { return TrailPoint{Vec3{k, 2.0 * k, 3.0 * k}, k, k}; }

void testConstruction() {
    bool threw = false;
    try {
        TrailBuffer bad(0);
        (void)bad;
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    assert(threw);

    TrailBuffer b(4);
    assert(b.capacity() == 4);
    assert(b.size() == 0);
    assert(b.empty());
    assert(!b.full());
}

void testFillAndOrder() {
    TrailBuffer b(4);
    for (int i = 0; i < 3; ++i) {
        b.push(pt(i));
    }
    assert(b.size() == 3);
    assert(!b.full());
    assert(b.oldest().time == 0.0);
    assert(b.newest().time == 2.0);
    for (std::size_t i = 0; i < b.size(); ++i) {
        assert(b[i].time == static_cast<double>(i));
    }
}

void testWrapAround() {
    TrailBuffer b(4);
    for (int i = 0; i < 10; ++i) {
        b.push(pt(i));
    }
    // Mantem apenas os 4 mais recentes: 6, 7, 8, 9 (mais antigo -> mais recente).
    assert(b.full());
    assert(b.size() == 4);
    assert(b.capacity() == 4);
    assert(b.oldest().time == 6.0);
    assert(b.newest().time == 9.0);
    for (std::size_t i = 0; i < 4; ++i) {
        assert(b[i].time == 6.0 + static_cast<double>(i));
        assert(b[i].position == (Vec3{b[i].time, 2.0 * b[i].time, 3.0 * b[i].time}));
    }

    std::size_t visited = 0;
    double expected = 6.0;
    b.forEach([&](std::size_t idx, const TrailPoint& p) {
        assert(idx == visited);
        assert(p.time == expected);
        ++visited;
        expected += 1.0;
    });
    assert(visited == 4);
}

void testNoReallocation() {
    TrailBuffer b(8);
    const TrailPoint* before = &b[0];
    for (int i = 0; i < 1000; ++i) {
        b.push(pt(i));
    }
    // O armazenamento fisico e o mesmo bloco: o endereco de algum slot coincide.
    bool sameBlock = false;
    for (std::size_t i = 0; i < b.size(); ++i) {
        if (&b[i] == before) {
            sameBlock = true;
        }
    }
    assert(sameBlock);
    assert(b.capacity() == 8);
}

void testClearAndBounds() {
    TrailBuffer b(3);
    b.push(pt(1));
    b.push(pt(2));
    b.clear();
    assert(b.empty());
    assert(b.capacity() == 3);

    bool threw = false;
    try {
        (void)b.newest();
    } catch (const std::out_of_range&) {
        threw = true;
    }
    assert(threw);

    b.push(pt(5));
    assert(b.size() == 1);
    assert(b.newest().time == 5.0);
    assert(b.oldest().time == 5.0);

    threw = false;
    try {
        (void)b.at(1);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    assert(threw);
}

void testCapacityOne() {
    TrailBuffer b(1);
    b.push(pt(1));
    b.push(pt(2));
    assert(b.size() == 1);
    assert(b.newest().time == 2.0);
}

} // namespace

int main() {
    testConstruction();
    testFillAndOrder();
    testWrapAround();
    testNoReallocation();
    testClearAndBounds();
    testCapacityOne();
    std::cout << "test_trail_buffer: OK\n";
    return 0;
}
