#pragma once

#include "aurora/domain/errors/Error.hpp"

#include <type_traits>
#include <utility>
#include <variant>

namespace aurora::domain::errors {

template <typename T, typename E = Error>
class Result {
public:
    static_assert(!std::is_void_v<T>, "Use Result<void, E> specialization");

    static Result ok(T value) {
        return Result(std::in_place_index<0>, std::move(value));
    }

    static Result err(E error) {
        return Result(std::in_place_index<1>, std::move(error));
    }

    [[nodiscard]] bool isOk() const noexcept {
        return storage_.index() == 0;
    }

    [[nodiscard]] bool isErr() const noexcept {
        return storage_.index() == 1;
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return isOk();
    }

    [[nodiscard]] const T& value() const& {
        return std::get<0>(storage_);
    }

    [[nodiscard]] T& value() & {
        return std::get<0>(storage_);
    }

    [[nodiscard]] T&& value() && {
        return std::get<0>(std::move(storage_));
    }

    [[nodiscard]] const E& error() const& {
        return std::get<1>(storage_);
    }

    [[nodiscard]] E& error() & {
        return std::get<1>(storage_);
    }

    [[nodiscard]] T valueOr(T fallback) const& {
        return isOk() ? std::get<0>(storage_) : std::move(fallback);
    }

    template <typename Fn>
    [[nodiscard]] auto map(Fn&& fn) const& {
        using U = std::invoke_result_t<Fn, const T&>;
        if (isErr()) {
            return Result<U, E>::err(std::get<1>(storage_));
        }
        if constexpr (std::is_void_v<U>) {
            std::forward<Fn>(fn)(std::get<0>(storage_));
            return Result<void, E>::ok();
        } else {
            return Result<U, E>::ok(std::forward<Fn>(fn)(std::get<0>(storage_)));
        }
    }

    template <typename Fn>
    [[nodiscard]] auto andThen(Fn&& fn) const& {
        using NextResult = std::invoke_result_t<Fn, const T&>;
        if (isErr()) {
            return NextResult::err(std::get<1>(storage_));
        }
        return std::forward<Fn>(fn)(std::get<0>(storage_));
    }

    template <typename Fn>
    [[nodiscard]] auto mapError(Fn&& fn) const& {
        using E2 = std::invoke_result_t<Fn, const E&>;
        if (isOk()) {
            return Result<T, E2>::ok(std::get<0>(storage_));
        }
        return Result<T, E2>::err(std::forward<Fn>(fn)(std::get<1>(storage_)));
    }

private:
    template <std::size_t I, typename Arg>
    explicit Result(std::in_place_index_t<I> idx, Arg&& arg)
        : storage_(idx, std::forward<Arg>(arg)) {}

    std::variant<T, E> storage_;
};

template <typename E>
class Result<void, E> {
public:
    static Result ok() {
        return Result(std::in_place_index<0>, std::monostate{});
    }

    static Result err(E error) {
        return Result(std::in_place_index<1>, std::move(error));
    }

    [[nodiscard]] bool isOk() const noexcept {
        return storage_.index() == 0;
    }

    [[nodiscard]] bool isErr() const noexcept {
        return storage_.index() == 1;
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return isOk();
    }

    [[nodiscard]] const E& error() const& {
        return std::get<1>(storage_);
    }

    template <typename Fn>
    [[nodiscard]] auto andThen(Fn&& fn) const& {
        using NextResult = std::invoke_result_t<Fn>;
        if (isErr()) {
            return NextResult::err(std::get<1>(storage_));
        }
        return std::forward<Fn>(fn)();
    }

private:
    template <std::size_t I, typename Arg>
    explicit Result(std::in_place_index_t<I> idx, Arg&& arg)
        : storage_(idx, std::forward<Arg>(arg)) {}

    std::variant<std::monostate, E> storage_;
};

} // namespace aurora::domain::errors
