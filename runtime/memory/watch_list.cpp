//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "watch_list.hpp"

namespace shade {
    void watch_list::add(watched_place &place, const uint64_t target) {
        place = {.target = target, .next = p_first, .is_released = 0};
        p_first = &place;
    }

    bool watch_list::remove(const watched_place &place) {
        p_first = place.next;

        return place.is_released == 0;
    }

    void watch_list::mark_released(const uint64_t address, const uint64_t size) const {
        for (auto *place = p_first; place != nullptr; place = place->next) {
            if (place->target >= address && place->target - address < size) {
                place->is_released = 1;
            }
        }
    }
} // shade
