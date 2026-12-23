#pragma once
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>

namespace ge::test {
[[noreturn]] inline void fail(const std::string_view message,
                              const std::source_location location = std::source_location::current()) {
    throw std::runtime_error(std::string(location.file_name()) + "(" + std::to_string(location.line()) +
                             "): " + std::string(message));
}

inline void require(const bool condition,
                    const std::string_view message,
                    const std::source_location location = std::source_location::current()) {
    if (!condition) {
        fail(message, location);
    }
}

template <class Exception, class Operation>
void expectThrow(Operation operation, const std::source_location location = std::source_location::current()) {
    try {
        operation();
    } catch (const Exception&) {
        return;
    }
    fail("Expected exception was not thrown", location);
}

template <class Suite> int run(Suite suite) {
    try {
        suite();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
} // namespace ge::test
