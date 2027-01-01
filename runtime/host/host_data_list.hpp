//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_HOST_DATA_LIST_HPP
#define SHADE_HOST_DATA_LIST_HPP

#include <memory>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <vector>

namespace shade {
    /// The objects that the host keeps in a runtime, one for each type. See /docs/runtime/host-interface.md#data-of-the-host.
    class host_data_list {
        private:
            using owned_object = std::unique_ptr<void, void (*)(void *)>;

            struct host_data {
                std::type_index type;
                owned_object object;
            };

            /// In the order in which they were made. There are only a few, so searching them one by one is fast.
            std::vector<host_data> p_objects;

            /// Returns nullptr if there is none.
            [[nodiscard]] void *find(std::type_index type) const;
            void add(std::type_index type, owned_object object);

        public:
            /// Makes the object at the first call for this type.
            template <typename type>
            [[nodiscard]] type &get() {
                static_assert(std::is_object_v<type> && std::is_same_v<type, std::remove_cv_t<type>>, "The data of the host must be a type without `const` or `&`.");
                static_assert(std::is_default_constructible_v<type>, "The data of the host must have a constructor without arguments.");

                if (auto *const object = find(typeid(type))) {
                    return *static_cast<type *>(object);
                }

                auto object = std::make_unique<type>();
                auto &result = *object;
                add(typeid(type), owned_object(object.release(), [](void *const address) { delete static_cast<type *>(address); }));

                return result;
            }

            /// Destroys the last object first. A destructor can still use the objects that were made before its own.
            void destroy_all();
    };
} // shade

#endif //SHADE_HOST_DATA_LIST_HPP
