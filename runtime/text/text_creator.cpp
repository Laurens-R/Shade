//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "text_creator.hpp"

#include <limits>
#include <new>

#include <shared/utils/text_header.hpp>
#include <shared/utils/unicode.hpp>

namespace shade {
    text_creator::text_creator(memory_manager &memory) : p_memory(memory) {
    }

    uint64_t text_creator::create_block(const uint64_t length, const uint64_t character_count, const block_origin origin) const {
        if (length > std::numeric_limits<uint64_t>::max() - extra_text_size) {
            return 0;
        }

        const auto block = p_memory.allocate(length + extra_text_size, origin);

        if (block == 0) {
            return 0;
        }

        const auto text = (new (reinterpret_cast<void *>(block)) text_header{.character_count = character_count})->get_text();
        reinterpret_cast<char *>(text)[length] = '\0';

        return text;
    }

    uint64_t text_creator::create(const std::string_view text, const uint64_t character_count, const block_origin origin) const {
        const stored_string part{.address = reinterpret_cast<uint64_t>(text.data()), .length = text.length()};

        return join({&part, 1}, text.length(), character_count, origin);
    }

    uint64_t text_creator::join(const std::span<const stored_string> texts, const uint64_t length, const uint64_t character_count, const block_origin origin) const {
        const auto result = create_block(length, character_count, origin);

        if (result == 0) {
            return 0;
        }

        auto *target = reinterpret_cast<char *>(result);

        for (const auto &part : texts) {
            target += part.get_text().copy(target, part.length);
        }

        return result;
    }

    stored_string text_creator::create_checked(const std::string_view text, const block_origin origin) const {
        if (const auto character_count = unicode::count_characters(text)) {
            const auto address = create(text, *character_count, origin);

            return {.address = address, .length = address == 0 ? 0 : text.length()};
        }

        const auto size = unicode::get_size_with_replacements(text);
        const auto address = create_block(size.byte_count, size.character_count, origin);

        if (address == 0) {
            return {};
        }

        unicode::copy_with_replacements(text, reinterpret_cast<char *>(address));

        return {.address = address, .length = size.byte_count};
    }
} // shade
