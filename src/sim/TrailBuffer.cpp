#include "pfs/sim/TrailBuffer.hpp"

#include <stdexcept>

namespace pfs {

TrailBuffer::TrailBuffer(std::size_t capacity) {
    if (capacity == 0) {
        throw std::invalid_argument("TrailBuffer: capacidade deve ser > 0");
    }
    data_.resize(capacity);
}

void TrailBuffer::push(const TrailPoint& point) noexcept {
    data_[head_] = point;
    head_ = (head_ + 1) % data_.size();
    if (size_ < data_.size()) {
        ++size_;
    }
}

void TrailBuffer::clear() noexcept {
    head_ = 0;
    size_ = 0;
}

std::size_t TrailBuffer::physicalIndex(std::size_t logical) const noexcept {
    const std::size_t cap = data_.size();
    const std::size_t start = (head_ + cap - size_) % cap;
    return (start + logical) % cap;
}

const TrailPoint& TrailBuffer::operator[](std::size_t i) const noexcept {
    return data_[physicalIndex(i)];
}

const TrailPoint& TrailBuffer::at(std::size_t i) const {
    if (i >= size_) {
        throw std::out_of_range("TrailBuffer::at: indice fora do intervalo");
    }
    return (*this)[i];
}

const TrailPoint& TrailBuffer::oldest() const {
    return at(0);
}

const TrailPoint& TrailBuffer::newest() const {
    if (size_ == 0) {
        throw std::out_of_range("TrailBuffer::newest: buffer vazio");
    }
    return (*this)[size_ - 1];
}

} // namespace pfs
