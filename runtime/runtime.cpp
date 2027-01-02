//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "runtime.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <fstream>
#include <ios>
#include <new>
#include <stdexcept>
#include <system_error>
#include <utility>

#include <compiler/backend/execution_error.hpp>
#include <compiler/backend/targets/native/machine_code_generator.hpp>
#include <shared/bytecode/external_function.hpp>
#include <shared/bytecode/file/bytecode_file.hpp>
#include <shared/bytecode/file/bytecode_file_error.hpp>
#include <shared/bytecode/module_variable_layout.hpp>
#include <shared/limits.hpp>
#include <shared/spelling.hpp>

#include "error_texts.hpp"
#include "host/host_value_calls.hpp"
#include "memory/memory_functions.hpp"
#include "program_checker.hpp"
#include "text/text_functions.hpp"
#include "thread_stack.hpp"

namespace shade {
    namespace {
        /// Returns nothing if the file cannot be read completely.
        std::optional<std::vector<std::byte>> read_file(const std::filesystem::path &path) {
            std::error_code error;
            const auto size = std::filesystem::file_size(path, error);

            //this also excludes a folder, which can be opened on macOS
            if (error) {
                return std::nullopt;
            }

            std::vector<std::byte> bytes(size);
            std::ifstream file(path, std::ios::binary);
            file.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(size));

            return file ? std::optional(std::move(bytes)) : std::nullopt;
        }

        constexpr std::string_view no_memory_text = "There is not enough memory for the program.";
    }

    void runtime::check_thread() const {
        if (p_is_debug_build && std::this_thread::get_id() != p_thread) {
            throw std::logic_error("runtime: the program is used by another thread than the one that loaded it.");
        }
    }

    void runtime::check_is_created(const std::string_view method) const {
        if (p_state != program_state::created) {
            throw std::logic_error(std::format("runtime: `{}` can only be used before `load`.", method));
        }
    }

    void runtime::check_is_not_loaded() const {
        if (p_state != program_state::created) {
            throw std::logic_error("runtime: `load` can only be called once.");
        }
    }

    std::unexpected<std::vector<load_error>> runtime::fail_to_load(const load_error_kind kind, const std::string_view text) {
        p_state = program_state::load_failed;

        return std::unexpected(std::vector{load_error{.kind = kind, .text = std::string(text), .path = ""}});
    }

    void runtime::set_stack_limit() {
        constexpr uintptr_t size = limits::maximum_stack_size + limits::reserved_stack_size;
        const char local = 0;
        const uintptr_t end = thread_stack::get_end() + limits::guard_stack_size;
        //the C++ compiler can place the variable at any address. The limit must not depend on that, because the same program could then fit in one build of the runtime and not in another
        const uintptr_t start = reinterpret_cast<uintptr_t>(&local) / limits::stack_alignment * limits::stack_alignment;
        const uintptr_t lowest_address = std::max(start - size, end);

        //the pages stay ready, so a later call does not have to do it again
        if (lowest_address < p_prepared_stack_address) {
            thread_stack::prepare(lowest_address);
            p_prepared_stack_address = lowest_address;
        }

        p_program->set_stack_limit(lowest_address);
    }

    source_place runtime::create_place(const bytecode_position &position) const {
        return position.line == 0 ? source_place{} : source_place{.file = p_files[get_index(position.file)], .line = position.line};
    }

    runtime_error runtime::create_error(const execution_error &error) const {
        //only the text of an external function is not known beforehand
        const bool is_external = error.kind == execution_error_kind::external_function_failed && p_external_failure;
        const auto text = is_external ? *p_external_failure : std::string(error_texts::get_text(error.kind));

        const auto place = create_place(error.position);

        return runtime_error(text, place.file, place.line);
    }

    void runtime::add_host_function(host_function function) {
        check_is_created("add_function");
        p_host_functions.add(std::move(function), p_host_types);
    }

    void runtime::add_library_folder(const std::filesystem::path &folder) {
        check_is_created("add_library_folder");
        p_c_functions.add_folder(folder);
    }

    std::optional<uint64_t> runtime::find_function_address(const host_declaration &declaration) const {
        if (p_program == nullptr) {
            throw std::logic_error("runtime: `find_function` needs a program that has been loaded.");
        }

        //a type that is not registered, or that is released in another way, belongs to no type of the program
        if (!p_host_types.find_missing_types(declaration).empty() || !p_host_types.find_release_errors(declaration).empty()) {
            return std::nullopt;
        }

        const auto searched = p_host_types.create_declaration(declaration);
        std::optional<uint64_t> address;

        for (const auto &callable : p_callable_functions) {
            if (callable.declaration != searched) {
                continue;
            }

            if (address) {
                throw std::logic_error(std::format("runtime: the program has more than one function `{}`. They only differ in a `{}` that C++ does not have.", searched.get_text(), spelling::types::keyword_constant));
            }

            address = p_program->get_address(callable.function);
        }

        return address;
    }

    void runtime::execute(const function_number function, const std::span<const uint64_t> arguments, const std::span<uint64_t> results) {
        //calls inside each other share the room on the stack
        if (p_call_depth == 0) {
            set_stack_limit();
        }

        const auto watches = p_memory.get_watches();
        p_call_depth++;
        const auto result = p_program->call(function, arguments, results);
        p_call_depth--;
        p_memory.restore_watches(watches);

        //the program can have ended in a call inside this one, and then that result counts
        if (result.kind == execution_result_kind::finished || p_state == program_state::ended) {
            return;
        }

        if (result.kind == execution_result_kind::runtime_error) {
            p_result = std::unexpected(create_error(result.error));
        } else {
            p_result = result.exit_code;
        }

        p_state = program_state::ended;
    }

    std::expected<int32_t, runtime_error> runtime::get_result() const {
        return p_result.value_or(0);
    }

    void runtime::throw_result() const {
        if (*p_result) {
            throw program_exit(**p_result);
        }

        throw p_result->error();
    }

    void runtime::check_is_callable() const {
        if (p_state == program_state::created || p_state == program_state::load_failed) {
            throw std::logic_error("runtime: this needs a program that has been loaded.");
        }

        check_thread();

        if (p_state == program_state::loaded) {
            throw std::logic_error("runtime: a function of the program can only be called after `run` has started.");
        }

        if (p_state == program_state::closed) {
            throw std::logic_error("runtime: a function of the program cannot be called after `end`.");
        }

        if (p_state == program_state::ended) {
            throw_result();
        }
    }

    void runtime::call(const function_number function, const std::span<const uint64_t> arguments, const std::span<uint64_t> results) {
        execute(function, arguments, results);

        if (p_state == program_state::ended) {
            throw_result();
        }
    }

    void runtime::release(const function_number release_function, const uint64_t address, const uint64_t step_function, const size_t step_count) {
        const std::array<uint64_t, 3> arguments = {address, step_function, step_count};
        execute(release_function, arguments, {});
    }

    std::expected<void, std::vector<load_error>> runtime::load(const bytecode_program &program) {
        check_is_not_loaded();
        //also correct if the backend throws
        p_state = program_state::load_failed;

        auto errors = program_checker::find_errors(program);
        p_host_types.close(program);
        errors.append_range(p_host_types.find_errors(program));
        errors.append_range(p_host_functions.complete(p_host_types));
        errors.append_range(p_host_functions.find_errors(program, p_host_types));

        if (!errors.empty()) {
            return std::unexpected(std::move(errors));
        }

        std::vector<external_target> targets;

        for (const auto &external : program.external_functions) {
            switch (external.kind) {
                case external_function_kind::host:
                    targets.emplace_back(host_target{.call = p_host_functions.find(external.declaration)->call, .context = this});
                    break;
                case external_function_kind::c_library:
                    targets.push_back(p_c_functions.find(external));
                    break;
                case external_function_kind::host_value_call:
                    targets.emplace_back(host_target{.call = &host_value_calls::call, .context = this});
                    break;
                case external_function_kind::host_value_release:
                    targets.emplace_back(host_target{.call = &host_value_calls::release, .context = this});
                    break;
            }
        }

        try {
            if (!p_memory.reserve(module_variable_layout::create(program).size)) {
                throw std::bad_alloc();
            }

            auto functions = memory_functions::create_table(p_memory);
            text_functions::add(functions);
            p_program = machine_code_generator::generate(program, targets, this, functions);
        } catch (const std::bad_alloc &) {
            return fail_to_load(load_error_kind::no_memory_left, no_memory_text);
        }

        if (program.is_debug_build) {
            p_memory.store_origins();
        }

        p_callable_functions = program.callable_functions;
        p_function_types = program.function_types;
        p_start_function = program.start_function;
        p_end_function = program.end_function;
        p_release_object_function = program.release_object_function;
        p_release_value_function = program.release_value_function;
        p_release_host_value_function = program.release_host_value_function;
        p_files = program.files;
        p_is_debug_build = program.is_debug_build;
        p_is_test_build = program.is_test_build;

        for (const auto &test : program.tests) {
            p_tests.push_back({.path = test.path, .place = create_place(test.position)});
            p_test_functions.push_back(test.function);
        }

        p_thread = std::this_thread::get_id();
        p_state = program_state::loaded;

        return {};
    }

    std::expected<void, std::vector<load_error>> runtime::load_file(const std::filesystem::path &path) {
        check_is_not_loaded();

        try {
            const auto bytes = read_file(path);

            if (!bytes) {
                return fail_to_load(load_error_kind::file_cannot_be_read, bytecode_file_error::create_unreadable().text);
            }

            return load_bytes(*bytes);
        } catch (const std::bad_alloc &) {
            return fail_to_load(load_error_kind::no_memory_left, no_memory_text);
        }
    }

    std::expected<void, std::vector<load_error>> runtime::load_bytes(const std::span<const std::byte> bytes) {
        check_is_not_loaded();

        try {
            const auto program = bytecode_file::read(bytes);

            if (!program) {
                return fail_to_load(load_error_kind::invalid_bytecode, program.error().text);
            }

            return load(*program);
        } catch (const std::bad_alloc &) {
            return fail_to_load(load_error_kind::no_memory_left, no_memory_text);
        }
    }

    std::expected<int32_t, runtime_error> runtime::run() {
        if (p_state == program_state::created || p_state == program_state::load_failed) {
            throw std::logic_error("runtime: `run` needs a program that has been loaded.");
        }

        if (p_state != program_state::loaded) {
            throw std::logic_error("runtime: `run` can only be called once.");
        }

        check_thread();
        p_state = program_state::running;

        if (p_start_function) {
            execute(*p_start_function, {}, {});
        }

        if (p_state != program_state::ended) {
            p_state = program_state::finished;
        }

        return get_result();
    }

    runtime::~runtime() {
        //the host gets no error here, because it could have called `end` itself
        try {
            (void) end();
        } catch (...) {
        }

        //also if `end` failed: a callable can still have values of Shade, and these must do nothing now
        p_state = program_state::closed;
        p_host_objects.destroy_all();
        //last, because all others can still use it
        p_host_data.destroy_all();
    }

    std::expected<int32_t, runtime_error> runtime::end() {
        if (p_state == program_state::closed) {
            return get_result();
        }

        if (p_state == program_state::running || p_call_depth > 0) {
            throw std::logic_error("runtime: `end` cannot be used while the program runs.");
        }

        if (p_state == program_state::finished && p_end_function) {
            check_thread();
            //also if this throws, a later call must not run the function again
            execute(*std::exchange(p_end_function, std::nullopt), {}, {});
        }

        //after `exit` or an error, nothing was released, so the blocks in use tell nothing
        const bool has_released = p_state == program_state::finished;
        //the host can still have values with a block, so the memory stays until the destructor
        p_state = program_state::closed;

        //without memory for the list this throws, and then the end function must not run again
        if (has_released) {
            p_remaining_origins = p_memory.get_origins(p_files);
        }

        return get_result();
    }

    runtime_string runtime::create_string(const std::string_view text) {
        check_is_callable();

        return object_creator(*this).create_string(text);
    }

    const std::vector<program_test> &runtime::get_tests() const {
        return p_tests;
    }

    bool runtime::has_ended() const {
        return p_result.has_value();
    }

    void runtime::run_test(const size_t number) {
        check_is_callable();

        if (p_state != program_state::finished || p_call_depth > 0) {
            throw std::logic_error("runtime: `run_test` cannot be used while the program runs.");
        }

        if (number >= p_test_functions.size()) {
            throw std::logic_error(std::format("runtime: the program has no test with the number {}.", number));
        }

        call(p_test_functions[number], {}, {});
    }

    source_place runtime::get_call_position() const {
        if (!p_is_test_build) {
            throw std::logic_error("runtime: `get_call_position` needs a test build.");
        }

        return create_place(p_program->get_call_position());
    }

    memory_usage runtime::get_memory_usage() const {
        return p_memory.get_usage();
    }

    std::vector<memory_origin> runtime::get_memory_origins() const {
        return p_state == program_state::closed ? p_remaining_origins : p_memory.get_origins(p_files);
    }

    void runtime::set_memory_limit(const size_t bytes) {
        p_memory.set_limit(bytes);
    }
} // shade
