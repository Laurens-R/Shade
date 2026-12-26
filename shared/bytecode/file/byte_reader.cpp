//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "byte_reader.hpp"

#include "number_encoding.hpp"

namespace shade {
    byte_reader::byte_reader(const std::span<const std::byte> bytes) : p_remaining_bytes(bytes) {
    }

    void byte_reader::fail() {
        p_has_failed = true;
        p_remaining_bytes = {};
    }

    uint8_t byte_reader::read_byte() {
        const auto bytes = read_bytes(1);
        return bytes.empty() ? uint8_t{0} : std::to_integer<uint8_t>(bytes.front());
    }

    uint64_t byte_reader::read_number(const uint64_t maximum) {
        constexpr size_t bit_count = std::numeric_limits<uint64_t>::digits;
        uint64_t number = 0;

        for (size_t shift = 0; shift < bit_count; shift += number_encoding::bits_per_byte) {
            const auto byte = read_byte();
            const uint64_t bits = byte & (number_encoding::continuation_bit - 1);

            //the last byte only has room for the highest bit
            if (bits << shift >> shift != bits) {
                break;
            }

            number |= bits << shift;

            if ((byte & number_encoding::continuation_bit) != 0) {
                continue;
            }

            //a last byte without bits is not needed, and `byte_writer` never writes it
            if (number > maximum || (byte == 0 && shift > 0)) {
                break;
            }

            return number;
        }

        fail();

        return 0;
    }

    size_t byte_reader::read_count() {
        const auto count = read_number(std::numeric_limits<uint64_t>::max());

        if (count > p_remaining_bytes.size()) {
            fail();
            return 0;
        }

        return count;
    }

    bool byte_reader::has_failed() const {
        return p_has_failed;
    }

    std::span<const std::byte> byte_reader::get_remaining_bytes() const {
        return p_remaining_bytes;
    }

    std::span<const std::byte> byte_reader::read_bytes(const size_t count) {
        if (count > p_remaining_bytes.size()) {
            fail();
            return {};
        }

        const auto bytes = p_remaining_bytes.first(count);
        p_remaining_bytes = p_remaining_bytes.subspan(count);

        return bytes;
    }

    void byte_reader::exchange(bool &value) {
        const auto number = read_byte();

        if (number > 1) {
            fail();
            return;
        }

        value = number == 1;
    }

    void byte_reader::exchange(int64_t &number) {
        number = static_cast<int64_t>(read_number(std::numeric_limits<uint64_t>::max()));
    }

    void byte_reader::exchange(std::string &text) {
        const auto bytes = read_bytes(read_count());
        text.assign(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    }
} // shade
