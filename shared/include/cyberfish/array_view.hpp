#pragma once

#include <cstddef>
#include <type_traits>
#include <utility>

namespace cyberfish {

// Non-owning contiguous view for the Arduino 2.0.12 toolchain (C++17).
template <class T>
class ArrayView {
public:
    constexpr ArrayView(T* data, std::size_t size) noexcept : data_(data), size_(size) {}

    template <class Container,
              class = std::enable_if_t<std::is_convertible_v<
                  decltype(std::declval<Container&>().data()), T*>>>
    constexpr ArrayView(Container& container) noexcept
        : ArrayView(container.data(), container.size()) {}

    constexpr T* begin() const noexcept { return data_; }
    constexpr T* end() const noexcept { return size_ == 0 ? data_ : data_ + size_; }
    constexpr std::size_t size() const noexcept { return size_; }
    constexpr T& operator[](std::size_t i) const noexcept { return data_[i]; }

private:
    T* data_;
    std::size_t size_;
};

} // namespace cyberfish
