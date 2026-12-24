//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_VALUE_HPP
#define SHADE_VALUE_HPP

#include <memory>
#include <utility>

#include "host/null_reference.hpp"
#include "host/value_release.hpp"

namespace shade {
    class runtime;
    class object_creator;
    template <typename type>
    struct argument_check;
    template <typename type>
    struct host_type;

    /// A struct of Shade that must be released, or a `std::array` with elements that must be. Its destructor does that, and also runs a destructor that is written in Shade. It has no value anymore after it has been moved. See /docs/runtime/external-functions.md#types-of-part-4.
    template <typename type>
    class value {
        private:
            /// A value without a block cannot find it. Null after a move.
            runtime *p_owner = nullptr;

            //C++ must not destroy the value, because Shade does that
            union {
                type p_value;
            };

            /// The value is written afterwards. Until it has an owner, nothing is released.
            explicit value() {
            }

            /// Moves the value out of the memory of Shade.
            explicit value(runtime &owner, type &moved) : p_owner(&owner), p_value(std::move(moved)) {
            }

            void check() const {
                if (p_owner == nullptr) {
                    null_reference::fail();
                }
            }

            /// Gives the value to another owner, without releasing it. Its memory exists as long as this object.
            type &give_up() {
                check();
                p_owner = nullptr;

                return p_value;
            }

            template <typename other>
            friend struct argument_check;
            template <typename other>
            friend struct host_type;
            friend class object_creator;

        public:
            value(value &&other) noexcept : p_value(std::move(other.p_value)) {
                p_owner = std::exchange(other.p_owner, nullptr);
            }

            value(const value &) = delete;
            value &operator=(const value &) = delete;

            value &operator=(value &&other) noexcept {
                if (this != &other) {
                    //as in Shade, the new value is stored before the old one is released
                    const value old_value(std::move(*this));
                    std::construct_at(std::addressof(p_value), std::move(other.p_value));
                    p_owner = std::exchange(other.p_owner, nullptr);
                }

                return *this;
            }

            ~value() {
                if (p_owner != nullptr) {
                    value_release::release_value(*std::exchange(p_owner, nullptr), p_value);
                }
            }

            /// Throws a `runtime_error` if the value has been moved.
            type &operator*() {
                check();

                return p_value;
            }

            const type &operator*() const {
                check();

                return p_value;
            }

            /// Throws a `runtime_error` if the value has been moved.
            type *operator->() {
                return std::addressof(**this);
            }

            const type *operator->() const {
                return std::addressof(**this);
            }
    };
} // shade

#endif //SHADE_VALUE_HPP
