//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "text_comparison.hpp"

namespace shade {
    bool text_comparison::are_equal(const stored_string &left, const stored_string &right) {
        if (left.address == 0 || right.address == 0) {
            return left.address == right.address;
        }

        if (left.length != right.length) {
            return false;
        }

        return left.address == right.address || left.get_text() == right.get_text();
    }

    int32_t text_comparison::compare(const stored_string &left, const stored_string &right) {
        //this reads bytes as unsigned numbers on every platform, also where a `char` has a sign
        return left.get_text().compare(right.get_text());
    }
} // shade
