//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_COUNTED_TOKEN_HPP
#define SHADE_COUNTED_TOKEN_HPP

#include <cstddef>

/// How many tokens have been made and destroyed. A token that is moved gives a new one.
struct token_counts {
    size_t made = 0;
    size_t destroyed = 0;

    [[nodiscard]] size_t get_alive() const {
        return made - destroyed;
    }
};

/// A part of a callable that counts how often it is made and destroyed.
class counted_token {
    private:
        token_counts *p_counts;

    public:
        explicit counted_token(token_counts &counts) : p_counts(&counts) {
            p_counts->made++;
        }

        counted_token(const counted_token &other) : p_counts(other.p_counts) {
            p_counts->made++;
        }

        counted_token &operator=(const counted_token &) = delete;

        ~counted_token() {
            p_counts->destroyed++;
        }
};

#endif //SHADE_COUNTED_TOKEN_HPP
