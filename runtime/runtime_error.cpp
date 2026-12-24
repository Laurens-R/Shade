//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "runtime_error.hpp"

#include <format>

namespace shade {
    namespace {
        std::string describe(const std::string &text, const std::string &file, const uint32_t line) {
            if (line == 0) {
                return text;
            }

            return file.empty() ? std::format("line {}: {}", line, text) : std::format("{}:{}: {}", file, line, text);
        }
    }

    runtime_error::runtime_error(const std::string &text, const std::string &file, const uint32_t line) : std::runtime_error(describe(text, file, line)), p_text(text), p_file(file), p_line(line) {
    }

    const std::string &runtime_error::get_text() const {
        return p_text;
    }

    const std::string &runtime_error::get_file() const {
        return p_file;
    }

    uint32_t runtime_error::get_line() const {
        return p_line;
    }
} // shade
