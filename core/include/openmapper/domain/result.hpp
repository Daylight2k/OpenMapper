#pragma once

#include <string>
#include <utility>
#include <variant>

namespace openmapper {

struct Error {
    std::string code;
    std::string message;
};

template <typename T>
class Result {
public:
    static Result<T> ok(T value) { return Result<T>(std::move(value)); }
    static Result<T> err(std::string code, std::string message) {
        return Result<T>(Error{std::move(code), std::move(message)});
    }

    bool hasValue() const noexcept { return std::holds_alternative<T>(storage_); }
    explicit operator bool() const noexcept { return hasValue(); }

    const T& value() const { return std::get<T>(storage_); }
    T& value() { return std::get<T>(storage_); }
    const Error& error() const { return std::get<Error>(storage_); }

private:
    explicit Result(T value) : storage_(std::move(value)) {}
    explicit Result(Error error) : storage_(std::move(error)) {}

    std::variant<T, Error> storage_;
};

template <>
class Result<void> {
public:
    static Result<void> ok() { return Result<void>(true, Error{}); }
    static Result<void> err(std::string code, std::string message) {
        return Result<void>(false, Error{std::move(code), std::move(message)});
    }

    bool hasValue() const noexcept { return ok_; }
    explicit operator bool() const noexcept { return ok_; }
    const Error& error() const { return error_; }

private:
    Result(bool ok, Error error) : ok_(ok), error_(std::move(error)) {}

    bool ok_;
    Error error_;
};

} // namespace openmapper
