//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "byte_writer.hpp"

#include "number_encoding.hpp"

namespace shade {
    void byte_writer::write_byte(const uint8_t value) {
        p_bytes.push_back(std::byte{value});
    }

    void byte_writer::write_number(uint64_t number) {
        while (number >= number_encoding::continuation_bit) {
            write_byte(static_cast<uint8_t>(number | number_encoding::continuation_bit));
            number >>= number_encoding::bits_per_byte;
        }

        write_byte(static_cast<uint8_t>(number));
    }

    const std::vector<std::byte> &byte_writer::get_bytes() const {
        return p_bytes;
    }

    std::vector<std::byte> byte_writer::take_bytes() {
        return std::exchange(p_bytes, {});
    }

    void byte_writer::write_bytes(const std::span<const std::byte> bytes) {
        p_bytes.append_range(bytes);
    }

    void byte_writer::exchange(const bool &value) {
        write_byte(value ? 1 : 0);
    }

    void byte_writer::exchange(const int64_t &number) {
        write_number(static_cast<uint64_t>(number));
    }

    void byte_writer::exchange(const std::string &text) {
        write_number(text.size());
        write_bytes(std::as_bytes(std::span(text)));
    }
} // shade
