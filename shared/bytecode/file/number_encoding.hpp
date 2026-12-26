//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_NUMBER_ENCODING_HPP
#define SHADE_NUMBER_ENCODING_HPP

#include <cstddef>
#include <cstdint>

/// How a number is divided over bytes (LEB128). See /docs/compiler/code-generation/bytecode-file.md#layout.
namespace shade::number_encoding {
    /// The number of bits of the number in each byte. The lowest ones come first.
    inline constexpr size_t bits_per_byte = 7;
    /// The bit that tells that another byte follows.
    inline constexpr uint8_t continuation_bit = 1 << bits_per_byte;
} // shade::number_encoding

#endif //SHADE_NUMBER_ENCODING_HPP
