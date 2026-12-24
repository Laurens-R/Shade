//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "runtime.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <new>
#include <stdexcept>
#include <utility>

#include <backend/execution_error.hpp>
#include <backend/machine_code_generator.hpp>
#include <shared/bytecode/module_variable_layout.hpp>
#include <shared/limits.hpp>

#include "error_texts.hpp"
#include "memory/memory_functions.hpp"
#include "program_checker.hpp"
#include "thread_stack.hpp"

namespace shade {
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

    void runtime::set_stack_limit() {
        constexpr uintptr_t size = limits::maximum_stack_size + limits::reserved_stack_size;
        const char local = 0;
        const uintptr_t end = thread_stack::get_end() + limits::guard_stack_size;
        const uintptr_t lowest_address = std::max(reinterpret_cast<uintptr_t>(&local) - size, end);

        //the pages stay ready, so a later call does not have to do it again
        if (lowest_address < p_prepared_stack_address) {
            thread_stack::prepare(lowest_address);
            p_prepared_stack_address = lowest_address;
        }

        p_program->set_stack_limit(lowest_address);
    }

    runtime_error runtime::create_error(const execution_error &error) const {
        //only the text of an external function is not known beforehand
        const bool is_external = error.kind == execution_error_kind::external_function_failed && p_external_failure;
        const auto text = is_external ? *p_external_failure : std::string(error_texts::get_text(error.kind));

        return runtime_error(text, error.position.line == 0 ? "" : p_files[get_index(error.position.file)], error.position.line);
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

        for (const auto &callable : p_callable_functions) {
            if (callable.declaration == searched) {
                return p_program->get_address(callable.function);
            }
        }

        return std::nullopt;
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

    void runtime::release(const function_number release_function, const struct_description &type, const void *const address) {
        const std::array<uint64_t, 3> arguments = {reinterpret_cast<uint64_t>(address), p_program->get_address(*type.step_function), type.step_count};
        execute(release_function, arguments, {});
    }

    std::expected<void, std::vector<load_error>> runtime::load(const bytecode_program &program) {
        if (p_state != program_state::created) {
            throw std::logic_error("runtime: `load` can only be called once.");
        }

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
            if (external.kind == external_function_kind::host) {
                targets.emplace_back(host_target{.call = p_host_functions.find(external.declaration)->call, .context = this});
            } else {
                targets.push_back(p_c_functions.find(external));
            }
        }

        try {
            if (!p_memory.reserve(module_variable_layout::create(program).size)) {
                throw std::bad_alloc();
            }

            p_program = machine_code_generator::generate(program, targets, this, memory_functions::create_table(p_memory));
        } catch (const std::bad_alloc &) {
            return std::unexpected(std::vector{load_error{.kind = load_error_kind::no_memory_left, .text = "There is not enough memory for the program.", .path = ""}});
        }

        if (program.is_debug_build) {
            p_memory.store_origins();
        }

        p_callable_functions = program.callable_functions;
        p_start_function = program.start_function;
        p_end_function = program.end_function;
        p_release_object_function = program.release_object_function;
        p_release_value_function = program.release_value_function;
        p_files = program.files;
        p_is_debug_build = program.is_debug_build;
        p_thread = std::this_thread::get_id();
        p_state = program_state::loaded;

        return {};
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
