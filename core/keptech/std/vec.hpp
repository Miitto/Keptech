#pragma once

#include <memory>
#include <vector>

namespace kt {
  template <typename T, typename Alloc = std::allocator<T>> class Vec : public std::vector<T> {
  public:
    template <typename F> void retain(const F& f) {
      auto it = std::remove_if(this->begin(), this->end(), [&](const T& v) { return !f(v); });
      this->erase(it, this->end());
    }

    Vec clone() const { return Vec(*this); }

    template <class Self> auto&& std(this Self&& self) { return std::forward<Self>(self); }

    Vec() = default;
    Vec(const Vec<T, Alloc>& vec) : std::vector<T>(vec) {}
    Vec& operator=(const Vec<T, Alloc>& vec) {
      std::vector<T>::operator=(vec);
      return *this;
    }
    Vec(Vec<T, Alloc>&& vec) noexcept : std::vector<T>(std::move(vec)) {}
    Vec& operator=(Vec<T, Alloc>&& vec) noexcept {
      std::vector<T>::operator=(std::move(vec));
      return *this;
    }
    Vec(const std::vector<T>& vec) : std::vector<T>(vec) {}
    Vec(std::vector<T>&& vec) : std::vector<T>(std::move(vec)) {}

    Vec(size_t count) : std::vector<T>(count) {}

    template <typename... Args> Vec(size_t count, Args&&... args) : std::vector<T>(count, std::forward<Args>(args)...) {}

    Vec(const Vec<T, Alloc>& vec, const Alloc& alloc) : std::vector<T>(vec, alloc) {}
    Vec(Vec<T, Alloc>&& vec, const Alloc& alloc) : std::vector<T>(std::move(vec), alloc) {}
    Vec(std::initializer_list<T> init, const Alloc& alloc = Alloc()) : std::vector<T>(init, alloc) {}
    Vec(const Alloc& alloc) : std::vector<T>(alloc) {}
    Vec(size_t count, const Alloc& alloc) : std::vector<T>(count, alloc) {}

    ~Vec() = default;
  };
} // namespace kt