#pragma once

#include <expected>

namespace kt {
  template <typename E> class Err : public std::unexpected<E> {
  public:
    using std::unexpected<E>::unexpected;
    using std::unexpected<E>::operator=;

    Err(const E& error) : std::unexpected<E>(error) {}
    Err(E&& error) : std::unexpected<E>(std::move(error)) {}
  };

  template <typename T, typename E> class Result : public std::expected<T, E> {
  public:
    using std::expected<T, E>::expected;
    using std::expected<T, E>::operator=;

    bool isOk() const { return this->has_value(); }

    bool isErr() const { return this->has_value() == false; }

    Result() = default;

    template <typename U = T>
      requires(!std::is_same_v<T, void> && std::is_constructible_v<T, U>)
    Result(const U& value) : std::expected<T, E>(value) {}

    template <typename U = T>
      requires(!std::is_same_v<T, void> && std::is_constructible_v<T, U>)
    Result(U&& value) : std::expected<T, E>(std::forward<U>(value)) {}

    Result(const std::unexpected<E>& error) : std::expected<T, E>(error) {}
    Result(std::unexpected<E>&& error) : std::expected<T, E>(std::move(error)) {}
    Result(const std::expected<T, E>& other) : std::expected<T, E>(other) {}
    Result(std::expected<T, E>&& other) : std::expected<T, E>(std::move(other)) {}
    Result& operator=(const std::expected<T, E>& other) {
      std::expected<T, E>::operator=(other);
      return *this;
    }
    Result& operator=(std::expected<T, E>&& other) {
      std::expected<T, E>::operator=(std::move(other));
      return *this;
    }
    Result(const E& error)
      requires(!std::is_same_v<T, E>)
        : std::expected<T, E>(std::unexpected(error)) {}
    Result(E&& error)
      requires(!std::is_same_v<T, E>)
        : std::expected<T, E>(std::unexpected(std::move(error))) {}

    static Result<T, E> Err(const E& error) { return Result<T, E>(std::unexpected(error)); }
  };
} // namespace kt