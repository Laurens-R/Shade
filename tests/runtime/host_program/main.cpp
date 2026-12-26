//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstdint>
#include <iostream>

#include <runtime/runtime.hpp>

namespace {
    int32_t multiply(const int32_t first, const int32_t second) {
        return first * second;
    }

    void write(const int32_t value) {
        std::cerr << "host: " << value << '\n';
    }
}

/// A host that only links `shade_runtime`. It does not build if that library needs the compiler or `shared/runtime`. The argument is the bytecode file.
int main(const int argument_count, const char *const *const arguments) {
    if (argument_count != 2) {
        return 100;
    }

    shade::runtime runtime;
    runtime.add_function<&multiply>("game::multiply");
    runtime.add_function<&write>("game::write");

    if (const auto loaded = runtime.load_file(arguments[1]); !loaded) {
        for (const auto &error : loaded.error()) {
            std::cerr << error.path << ": " << error.text << '\n';
        }

        return 101;
    }

    if (const auto result = runtime.run(); !result) {
        std::cerr << result.error().what() << '\n';

        return 102;
    }

    const auto update = runtime.find_function<int32_t(int32_t)>("game::update");

    return update ? (*update)(20) : 103;
}
