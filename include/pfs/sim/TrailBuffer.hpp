#pragma once

#include "pfs/core/Vec3.hpp"

#include <cstddef>
#include <vector>

namespace pfs {

/// Ponto de uma trilha.
struct TrailPoint {
    Vec3 position{};
    double density{0.0};
    double time{0.0};
};

/// Buffer circular de capacidade fixa. Toda a memoria e alocada no construtor;
/// push() sobrescreve o ponto mais antigo quando cheio, sem realocacoes.
/// Indice 0 = ponto mais antigo, size()-1 = mais recente.
class TrailBuffer {
public:
    explicit TrailBuffer(std::size_t capacity);

    void push(const TrailPoint& point) noexcept;
    void clear() noexcept;

    [[nodiscard]] std::size_t size() const noexcept { return size_; }
    [[nodiscard]] std::size_t capacity() const noexcept { return data_.size(); }
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
    [[nodiscard]] bool full() const noexcept { return size_ == data_.size(); }

    /// Acesso sem verificacao (pre-condicao: i < size()).
    [[nodiscard]] const TrailPoint& operator[](std::size_t i) const noexcept;

    /// Acesso com verificacao; lanca std::out_of_range.
    [[nodiscard]] const TrailPoint& at(std::size_t i) const;

    [[nodiscard]] const TrailPoint& oldest() const;
    [[nodiscard]] const TrailPoint& newest() const;

    /// Percorre do mais antigo ao mais recente: f(index, point).
    template <typename F>
    void forEach(F&& f) const {
        for (std::size_t i = 0; i < size_; ++i) {
            f(i, (*this)[i]);
        }
    }

private:
    [[nodiscard]] std::size_t physicalIndex(std::size_t logical) const noexcept;

    std::vector<TrailPoint> data_;
    std::size_t head_{0}; ///< proxima posicao de escrita
    std::size_t size_{0};
};

} // namespace pfs
