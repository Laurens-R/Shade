//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_RUNTIME_HPP
#define SHADE_RUNTIME_HPP

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>

#include <compiler/backend/execution_result.hpp>
#include <compiler/backend/targets/native/machine_program.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/callable_function.hpp>
#include <shared/bytecode/function_declaration.hpp>
#include <shared/bytecode/function_type_description.hpp>

#include "function.hpp"
#include "host/function_creator.hpp"
#include "host/host_data_list.hpp"
#include "host/host_declaration.hpp"
#include "host/host_function.hpp"
#include "host/host_function_list.hpp"
#include "host/host_function_maker.hpp"
#include "host/host_function_object_list.hpp"
#include "host/host_type.hpp"
#include "host/host_type_list.hpp"
#include "host/object_creator.hpp"
#include "host/struct_registration.hpp"
#include "libraries/c_function_finder.hpp"
#include "load_error.hpp"
#include "memory/memory_manager.hpp"
#include "memory/memory_origin.hpp"
#include "memory/memory_usage.hpp"
#include "owned_array.hpp"
#include "owned_function.hpp"
#include "owned_reference.hpp"
#include "program_exit.hpp"
#include "program_state.hpp"
#include "program_test.hpp"
#include "runtime_error.hpp"
#include "runtime_string.hpp"
#include "source_place.hpp"
#include "value.hpp"

namespace shade {
    /// Runs one Shade program. This is the interface for the host, see /docs/runtime/host-interface.md.
    class runtime {
        private:
            program_state p_state = program_state::created;
            bool p_is_debug_build = false;
            bool p_is_test_build = false;
            /// The thread that called `load`.
            std::thread::id p_thread;
            host_type_list p_host_types;
            host_function_list p_host_functions;
            host_data_list p_host_data;
            /// Before the program, because the code contains its address.
            memory_manager p_memory{this};
            /// Before the program, so that the libraries are released after it.
            c_function_finder p_c_functions{*this};
            std::unique_ptr<machine_program> p_program;
            std::vector<callable_function> p_callable_functions;
            std::vector<program_test> p_tests;
            /// The functions of these tests, in the same order.
            std::vector<function_number> p_test_functions;
            /// The function types that the host can make a value of.
            std::vector<function_type_description> p_function_types;
            /// The address of the function that calls a value of the host, for each C++ function type that has been used.
            std::unordered_map<std::type_index, uint64_t> p_host_value_functions;
            /// The function values of the host that still exist.
            host_function_object_list p_host_objects;
            std::optional<function_number> p_start_function;
            std::optional<function_number> p_end_function;
            std::optional<function_number> p_release_object_function;
            std::optional<function_number> p_release_value_function;
            std::optional<function_number> p_release_host_value_function;
            /// The blocks that were left after the end function.
            std::vector<memory_origin> p_remaining_origins;
            /// The names of the source files, for the errors.
            std::vector<std::string> p_files;
            /// How `exit` or a runtime error ended the program. Empty until then.
            std::optional<std::expected<int32_t, runtime_error>> p_result;
            /// Why the external function that ends the program now has failed.
            std::optional<std::string> p_external_failure;
            /// The number of calls of the host that are busy.
            size_t p_call_depth = 0;
            /// The lowest address down to which the stack has been made ready.
            uintptr_t p_prepared_stack_address = std::numeric_limits<uintptr_t>::max();

            void check_thread() const;
            void check_is_created(std::string_view method) const;
            /// Throws if something has been loaded before, also if that failed.
            void check_is_not_loaded() const;
            /// The result of a method that loads and has found one error.
            std::unexpected<std::vector<load_error>> fail_to_load(load_error_kind kind, std::string_view text);
            /// Throws if the host cannot use the program now. If it has ended, that is what ended it.
            void check_is_callable() const;
            void set_stack_limit();
            /// Without a file if the source has no place for it.
            [[nodiscard]] source_place create_place(const bytecode_position &position) const;
            [[nodiscard]] runtime_error create_error(const execution_error &error) const;

            void add_host_function(host_function function);
            [[nodiscard]] std::optional<uint64_t> find_function_address(const host_declaration &declaration) const;

            /// Runs a function. If the program ends, the state and the result are stored.
            void execute(function_number function, std::span<const uint64_t> arguments, std::span<uint64_t> results);
            /// A call of the host, after `check_is_callable`. Throws if the program ends now.
            void call(function_number function, std::span<const uint64_t> arguments, std::span<uint64_t> results);
            /// How the program ended, or 0 if it finished normally.
            [[nodiscard]] std::expected<int32_t, runtime_error> get_result() const;
            [[noreturn]] void throw_result() const;
            /// Runs one of the functions that release something. If the program ends, the next call of the host throws that.
            void release(function_number release_function, uint64_t address, uint64_t step_function, size_t step_count);

            template <typename result, typename... parameters>
            static host_declaration create_declaration(const std::string_view path, result (*)(parameters...)) {
                return host_declaration::create<result, parameters...>(path);
            }

            template <typename type>
            struct_registration<type> register_struct(const std::string_view path, const std::string_view method, const bool is_optional) {
                static_assert(std::is_class_v<type> && memory_host_type<type>::exists, "A registered struct must have a standard layout, and it must be possible to move it.");
                check_is_created(method);

                return struct_registration<type>(p_host_types, p_host_types.add_struct({.path = std::string(path), .type = typeid(type), .size = std::is_empty_v<type> ? 0 : sizeof(type), .alignment = alignof(type), .is_optional = is_optional}));
            }

            template <typename type>
            void register_enum(const std::string_view path, const std::string_view method, const bool is_optional) {
                static_assert(std::is_scoped_enum_v<type>, "Only an `enum class` can be registered.");
                using integer_type = std::underlying_type_t<type>;
                static_assert(host_type<integer_type>::exists && !std::is_same_v<integer_type, bool>, "The integer type of the enum does not exist in Shade. Use a type such as int32_t.");
                check_is_created(method);
                p_host_types.add_enum({.path = std::string(path), .type = typeid(type), .integer_type = host_type<integer_type>::describe(), .is_optional = is_optional});
            }

            friend class function_call;
            friend class function_creator;
            friend class host_call_guard;
            friend class host_value_calls;
            friend class object_creator;
            friend class value_release;

        public:
            explicit runtime() = default;
            runtime(const runtime &) = delete;
            runtime &operator=(const runtime &) = delete;
            /// Does the same as `end`, destroys the functions of `create_function` that are left and the data of the host, and gives back all memory. A value that the host still owns must not exist anymore.
            ~runtime();

            /// Connects a function of C++ to the function with `@external_host` that has this path. The types are derived from the function. Throws a `std::logic_error` after `load`, or if the function is registered twice.
            template <auto host_function>
            void add_function(const std::string_view path) {
                add_host_function(host_function_maker<host_function>::make(path, false));
            }

            /// The same, for a function that the program does not have to declare.
            template <auto host_function>
            void add_optional_function(const std::string_view path) {
                add_host_function(host_function_maker<host_function>::make(path, true));
            }

            /// Connects a struct of C++ to the struct with this path. Every field must be registered with the result. Throws a `std::logic_error` after `load`, or if the type or path is registered twice.
            template <typename type>
            struct_registration<type> add_struct(const std::string_view path) {
                return register_struct<type>(path, "add_struct", false);
            }

            /// The same, for a struct that the program does not have to contain.
            template <typename type>
            struct_registration<type> add_optional_struct(const std::string_view path) {
                return register_struct<type>(path, "add_optional_struct", true);
            }

            /// Connects an `enum class` to the enum with this path. Throws a `std::logic_error` after `load`, or if the type or path is registered twice.
            template <typename type>
            void add_enum(const std::string_view path) {
                register_enum<type>(path, "add_enum", false);
            }

            /// The same, for an enum that the program does not have to contain.
            template <typename type>
            void add_optional_enum(const std::string_view path) {
                register_enum<type>(path, "add_optional_enum", true);
            }

            /// The object of this type that belongs to this runtime. The first call makes it. It is destroyed by the destructor of the runtime, after the program has ended, and must not contain values of Shade. Can be used in every state.
            template <typename type>
            [[nodiscard]] type &get_host_data() {
                check_thread();

                return p_host_data.get<type>();
            }

            /// Adds a folder in which C libraries are searched, before the operating system does. Throws a `std::logic_error` after `load`.
            void add_library_folder(const std::filesystem::path &folder);

            /// Returns all reasons why the program cannot be loaded. The bytecode is not needed afterwards. Throws a `std::logic_error` if `load` has been called before.
            [[nodiscard]] std::expected<void, std::vector<load_error>> load(const bytecode_program &program);

            /// Loads a bytecode file. See /docs/runtime/standalone-programs.md#the-runtime-library.
            [[nodiscard]] std::expected<void, std::vector<load_error>> load_file(const std::filesystem::path &path);

            /// Loads the contents of a bytecode file, for a host that keeps them somewhere else, such as inside its own executable. They are not needed afterwards.
            [[nodiscard]] std::expected<void, std::vector<load_error>> load_bytes(std::span<const std::byte> bytes);

            /// Runs the module-level statements and `main`, and returns the exit code. Throws a `std::logic_error` if no program is loaded, or if it has been run before.
            [[nodiscard]] std::expected<int32_t, runtime_error> run();

            /// Releases the variables of modules. Returns how the program ended, here or before: the runtime error, the code of `exit`, or otherwise 0. A second call returns the same. The blocks that are left keep their memory until the destructor, so releasing a value of the host does nothing from now on. Throws a `std::logic_error` while the program runs.
            [[nodiscard]] std::expected<int32_t, runtime_error> end();

            /// The tests of the main file, in the order of the source. Empty if the program is not a test build, or if nothing is loaded.
            [[nodiscard]] const std::vector<program_test> &get_tests() const;

            /// Whether a runtime error or `exit` has ended the program. The result of `run` and `end` does not tell this for `exit 0`.
            [[nodiscard]] bool has_ended() const;

            /// Calls the test with this index in the list. Throws a `runtime_error` or `program_exit` if the program ends, and a `std::logic_error` if there is no such test, before `run` has finished, or after `end`. See /docs/runtime/testing.md#running-the-tests-of-a-file.
            void run_test(size_t number);

            /// The place of the check that calls the host function now. Throws a `std::logic_error` if the program is not a test build. See /docs/runtime/testing.md#position-of-a-check.
            [[nodiscard]] source_place get_call_position() const;

            [[nodiscard]] memory_usage get_memory_usage() const;
            /// The lines that created the blocks in use, or after `end`, the blocks that were left if the program finished normally. Empty in a release build.
            [[nodiscard]] std::vector<memory_origin> get_memory_origins() const;
            /// From now on, a request that needs more in total fails, as if there is no memory left. Also possible before `load`.
            void set_memory_limit(size_t bytes);

            /// Creates a string with a copy of the text. Each sequence of bytes that is not valid UTF-8 becomes �. Throws a `runtime_error` if there is no memory left, and a `std::logic_error` if the program cannot be used now.
            [[nodiscard]] runtime_string create_string(std::string_view text);

            /// Creates an object with its own memory. If the struct has constructors in Shade, it calls the one with exactly these parameters. Without one, the argument is one value, or nothing for the zero value. Null if there is no memory left. Throws a `std::logic_error` if the program cannot be used now, or if the arguments do not fit.
            template <typename type, typename... argument_types>
            [[nodiscard]] owned_reference<type> create_object(argument_types... arguments) {
                check_is_callable();

                return object_creator(*this).create_object<type, argument_types...>(std::move(arguments)...);
            }

            /// Creates a value without a block, in the same way as `create_object`. It is for a struct that must be released, and for a `std::array` with elements that must be. Each element of an array gets its zero value, or is moved out of the argument, which is a `std::array` with a `shade::value` for each element. Throws the same errors, and a `runtime_error` if one of these has been moved already.
            template <typename type, typename... argument_types>
            [[nodiscard]] value<type> create_value(argument_types... arguments) {
                check_is_callable();

                return object_creator(*this).create_value<type, argument_types...>(std::move(arguments)...);
            }

            /// Creates an array in which each element has its zero value. Braces always give elements, because the type of the length cannot be derived from them. Throws a `runtime_error` if there is no memory left, and a `std::logic_error` if the program cannot be used now, or if the elements have no zero value.
            template <typename type, std::integral length_type>
            [[nodiscard]] owned_array<type> create_array(const length_type length) {
                check_is_callable();

                return object_creator(*this).create_array<type>(static_cast<size_t>(length));
            }

            /// Creates an array, and moves these elements into it. Throws the same errors.
            template <typename type>
            [[nodiscard]] owned_array<type> create_array(std::vector<type> elements) {
                check_is_callable();

                return object_creator(*this).create_array<type>(std::move(elements));
            }

            /// Makes a function value out of a lambda or function object of C++, as in `create_function<void(int32_t)>([&](int32_t value) { })`. It is moved to the memory of the program, and destroyed when the value is released, or else by the destructor of the runtime. If it can be called with a `shade::runtime &` before the other arguments, it gets the runtime. Throws a `runtime_error` if there is no memory left, and a `std::logic_error` if the program cannot be used now, or if it has no such function type that the host can use.
            template <typename type, typename callable_type>
            [[nodiscard]] owned_function<type> create_function(callable_type callable) {
                check_is_callable();

                return function_creator(*this).create<type>(std::move(callable));
            }

            /// Finds a function of the program by its path and types, as in `find_function<void(double)>("game::update")`. Empty if there is none. Throws a `std::logic_error` if no program is loaded, or if two functions are the same for C++.
            template <typename type>
            [[nodiscard]] std::optional<function<type>> find_function(const std::string_view path) const {
                const auto address = find_function_address(create_declaration(path, static_cast<type *>(nullptr)));

                return address ? std::optional(function<type>(*address, 0)) : std::nullopt;
            }
    };
} // shade

#endif //SHADE_RUNTIME_HPP
