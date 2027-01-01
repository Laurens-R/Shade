//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_VALUE_RELEASE_HPP
#define SHADE_VALUE_RELEASE_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <type_traits>
#include <typeindex>
#include <typeinfo>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    template <typename type>
    class owned_array;
    template <typename type>
    class owned_function;
    template <typename type>
    class owned_reference;
    class runtime;
    class runtime_string;
    struct struct_description;

    /// What the destructors of the owned types do. Nothing gives an error: if a destructor in Shade ends the program, the next call of the host throws that. See /docs/runtime/external-functions.md#creating-and-releasing.
    class value_release {
        private:
            template <typename type>
            static constexpr bool is_fixed_array = false;

            template <typename type, size_t length>
            static constexpr bool is_fixed_array<std::array<type, length>> = true;

            template <typename type>
            static constexpr bool is_owner = false;

            template <typename type>
            static constexpr bool is_owner<owned_array<type>> = true;

            template <typename type>
            static constexpr bool is_owner<owned_function<type>> = true;

            template <typename type>
            static constexpr bool is_owner<owned_reference<type>> = true;

            /// False after the program has ended, because everything is given back at once then. A debug build also refuses another thread.
            static bool can_release(const runtime &owner);
            /// The runtime of a value that has a block of its own.
            static runtime &find_owner(const void *address);

            static bool needs_release(const runtime &owner, std::type_index type);
            /// Runs one of the functions that release something, for a struct that needs a release.
            static void run_steps(runtime &owner, const std::optional<function_number> &release_function, const void *address, std::type_index type) noexcept;
            static void release_struct(const void *address, std::type_index type) noexcept;
            static void release_struct_value(runtime &owner, const void *address, std::type_index type) noexcept;
            static void free_block(const void *address) noexcept;
            /// From here on, the block of an array no longer counts as in use. It waits on the list of blocks that must be released, in front of the one that is returned.
            static uint64_t begin_array(runtime &owner, const void *address) noexcept;
            /// Gives the memory back, unless the program has ended meanwhile.
            static void end_array(runtime &owner, uint64_t first_released) noexcept;

            /// Releases elements that are next to each other, the last one first.
            template <typename type>
            static void release_elements(runtime &owner, type *const first, const uint64_t length) {
                using element = std::remove_const_t<type>;

                if constexpr (is_fixed_array<element>) {
                    for (uint64_t index = length; index > 0; --index) {
                        release_elements(owner, first[index - 1].data(), first[index - 1].size());
                    }
                } else if constexpr (is_owner<element>) {
                    for (uint64_t index = length; index > 0; --index) {
                        const_cast<element &>(first[index - 1]).reset();
                    }
                } else if constexpr (std::is_same_v<element, runtime_string>) {
                    for (uint64_t index = length; index > 0; --index) {
                        const_cast<element &>(first[index - 1]).release();
                    }
                } else if constexpr (std::is_class_v<element>) {
                    if (!needs_release(owner, typeid(element))) {
                        return;
                    }

                    for (uint64_t index = length; index > 0; --index) {
                        release_struct_value(owner, first + (index - 1), typeid(element));
                    }
                }
            }

        public:
            /// Whether the program still has what the host needs to release the struct. A release build removes it if the program never exchanges the struct with the host. See /docs/runtime/host-interface.md#what-a-release-build-removes.
            [[nodiscard]] static bool can_release_struct(const runtime &owner, const struct_description &description);

            /// Subtracts one string from the count of the text, which must not be null. The last one gives back its memory. This never happens for a literal, which has no block.
            static void release_text(uint64_t address) noexcept;

            /// Releases the object of an `owned ref func`, which must not be null. Only its release address tells what it has captured.
            static void release_function(uint64_t address) noexcept;

            /// Releases an object with a block of its own, which must not be null.
            template <typename type>
            static void release_object(type *const object) noexcept {
                if constexpr (std::is_same_v<type, runtime_string>) {
                    release_array(object, 1);
                } else if constexpr (std::is_class_v<type>) {
                    release_struct(object, typeid(type));
                } else {
                    free_block(object);
                }
            }

            /// Releases an array with everything in it, which must not be null.
            template <typename type>
            static void release_array(type *const first, const uint64_t length) noexcept {
                auto &owner = find_owner(first);

                if (can_release(owner)) {
                    const auto first_released = begin_array(owner, first);
                    release_elements(owner, first, length);
                    end_array(owner, first_released);
                }
            }

            /// Releases a struct or fixed array without a block.
            template <typename type>
            static void release_value(runtime &owner, type &value) noexcept {
                release_elements(owner, std::addressof(value), 1);
            }
    };
} // shade

#endif //SHADE_VALUE_RELEASE_HPP
