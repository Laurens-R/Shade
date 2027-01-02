//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_LIMITS_HPP
#define SHADE_LIMITS_HPP

#include <cstddef>

/// All limits of Shade. They are the same on every platform, and are never written anywhere else in the code. A value can be changed here: the checks below do not compile if it no longer works on every platform. See /docs/compiler/code-generation/limits.md.
namespace shade::limits {
    inline constexpr size_t kibibyte = 1024;
    inline constexpr size_t mebibyte = 1024 * kibibyte;

    //the size of code

    /// The number of instructions and operands of the bytecode in one function.
    inline constexpr size_t maximum_function_size = 32'768;
    /// The number of instructions and operands of the bytecode in all functions together.
    inline constexpr size_t maximum_program_size = 4'194'304;
    /// What each function counts for in the size of the program, next to its instructions and operands. Its start and end need machine code as well.
    inline constexpr size_t function_size_in_program = 8;

    //the stack

    /// The stack that a thread has at least: the default of Windows.
    inline constexpr size_t smallest_thread_stack_size = 1 * mebibyte;
    /// What the host can use of it before it calls Shade.
    inline constexpr size_t host_stack_size = 128 * kibibyte;
    /// What stays free for the registers that a function saves, and for C functions.
    inline constexpr size_t reserved_stack_size = 128 * kibibyte;
    /// What stays free at the end of the stack of a thread, because the operating system uses it to notice that the stack is full.
    inline constexpr size_t guard_stack_size = 64 * kibibyte;
    /// The stack pointer is always a multiple of this when a function is called, on every platform.
    inline constexpr size_t stack_alignment = 16;
    /// The smallest part of the stack that an operating system makes usable at once.
    inline constexpr size_t smallest_page_size = 4 * kibibyte;
    /// What all calls in Shade can use together.
    inline constexpr size_t maximum_stack_size = smallest_thread_stack_size - host_stack_size - reserved_stack_size;
    /// The stack slots of one function. A larger function could never run.
    inline constexpr size_t maximum_slots_size = maximum_stack_size;
    /// A temporary place for replacing a value. A larger one is a block of the memory manager. Asking for a block takes little time compared with copying more than this.
    inline constexpr size_t maximum_temporary_slot_size = 4 * kibibyte;

    /// The number of bytes that a function copies or clears itself. The C library does it for a larger size, which takes less time from 64 bytes. See /docs/compiler/code-generation/backend.md#copying-and-clearing-memory.
    inline constexpr size_t maximum_inline_copy_size = 32;

    //the memory

    /// The variables of all modules together. Every computer that Shade supports has more.
    inline constexpr size_t maximum_module_variables_size = 1024 * mebibyte;
    /// The largest alignment of a type: that of a SIMD value.
    inline constexpr size_t maximum_alignment = 16;
    /// The largest alignment of what comes from outside Shade: a struct for C, and a callable of the host. It is that of an address and of the largest numbers.
    inline constexpr size_t maximum_external_alignment = 8;

    /// The place on the stack for the text of a number or character. `number_text` checks that every number fits.
    inline constexpr size_t loose_text_size = 32;

    //calls

    /// The number of parameters that a function in the machine layer can have.
    inline constexpr size_t maximum_machine_parameter_count = 32;
    /// The number of parameters of a function of Shade that are passed directly. If there are more, the last ones are passed in memory. One place stays free for the object of a function value.
    inline constexpr size_t maximum_direct_parameter_count = maximum_machine_parameter_count - 1;
    /// The number of parameters or arguments of a C function. It cannot get the last ones in memory, because it does not know that rule of Shade. It never gets an object.
    inline constexpr size_t maximum_c_value_count = maximum_machine_parameter_count;
    /// A struct can take this many registers in a call of a C function, also as a result.
    inline constexpr size_t c_struct_value_count = 4;

    //the source

    /// The number of members, indexes and calls that can follow one value.
    inline constexpr size_t maximum_chain_length = 128;
    /// How deeply generic types and functions can need each other.
    inline constexpr size_t maximum_instance_level = 64;
    /// The number of characters in the full name of an instance. A name that doubles at each level, as in `pair<T, T>`, would use all memory long before the maximum level.
    inline constexpr size_t maximum_instance_name_length = 65'536;
    /// A list of at most this many definitions is searched one by one for a name. That is faster than a table for a short list. See /docs/compiler/parser/definitions.md#finding-a-name.
    inline constexpr size_t names_without_table = 16;
    /// The number of bytes of a text that the compiler calculates from constants. Constants that each join the one before them twice would use all memory after a few lines.
    inline constexpr size_t maximum_constant_text_length = 16 * mebibyte;

    //the language server, see /docs/integrations/lsp.md

    /// The number of bytes of one message of an editor. A larger number in its header can only be a mistake, and is not used to ask for memory.
    inline constexpr size_t maximum_message_size = 1024 * mebibyte;

    //the optimizer, see /docs/compiler/optimizer.md#limits

    /// How often variables of modules without a use are searched after all other passes. Each time can remove the last use of another variable or function.
    inline constexpr size_t maximum_unused_removal_rounds = 4;
    /// The number of instructions and operands of a function that is put at the place of all of its calls. If it has only one call, the next limit counts.
    inline constexpr size_t maximum_replacing_function_size = 16;
    /// The same for a function with only one call, which disappears afterwards. The program does not become larger, but a large caller takes more time to compile.
    inline constexpr size_t maximum_only_call_function_size = 1024;
    /// The stack slots that a function can get from all calls together that are replaced in it, in bytes. It always needs that room, also if it does not reach the calls.
    inline constexpr size_t maximum_replacing_slots_size = 64;
    /// The stack slots that a function can get from all macros together that are put in it, in bytes. A function that calls itself needs them at each level, so this decides how deep it can go.
    inline constexpr size_t maximum_macro_slots_size = 4 * kibibyte;
    /// The stack slots of a function together with those of all calls that are replaced in it, with their alignment. It is lower than the largest size of one function, because a part of the stack is always in use before a function starts.
    inline constexpr size_t maximum_replacing_stack_size = 512 * kibibyte;
    /// The instructions of both sides of a `branch` that is replaced by a `select`, together with the `select`s. All of them always run afterwards.
    inline constexpr size_t maximum_select_instruction_count = 4;
    /// The number of values in memory that the optimizer remembers at the same time, to leave out a `load`.
    inline constexpr size_t maximum_remembered_values = 32;
    /// The number of ranges of bytes that are written again later in the block, which the optimizer remembers at the same time to leave out an earlier write.
    inline constexpr size_t maximum_overwritten_ranges = 32;
    /// The number of parts in which one copy of a struct is divided, to keep the struct in registers.
    inline constexpr size_t maximum_copied_parts = 16;
    /// The number of calculations that move from one loop to before it. Each of them needs a register during the complete loop.
    inline constexpr size_t maximum_moved_calculations = 8;
    /// The number of rounds of a loop that is replaced by its rounds.
    inline constexpr size_t maximum_unrolled_rounds = 8;
    /// The instructions and operands of all rounds of such a loop together.
    inline constexpr size_t maximum_unrolled_size = 128;
    /// How many rounds of a small loop run with a single condition.
    inline constexpr size_t joined_round_count = 4;
    /// The instructions and operands of one round of such a loop.
    inline constexpr size_t maximum_joined_round_size = 64;
    /// The number of calculations that are followed to find how far an address moves for each round. An address normally needs less than ten.
    inline constexpr size_t maximum_address_calculations = 32;

    //what the platforms can do, which the limits above must respect

    /// The machine code for one instruction or operand, in bytes. The largest one that was measured is 32: a host call with a result, in a function with large stack slots. It is an estimate for the checks below. No limit follows from it for the user.
    inline constexpr size_t maximum_code_size_per_instruction = 32;
    /// What a `simd_shuffle` of 256 bits counts for in the size of a function, next to the instruction and its operands. It can need 160 bytes of machine code.
    inline constexpr size_t additional_shuffle_size = 3;
    /// How far a conditional jump of ARM64 reaches, in bytes. x64 reaches further.
    inline constexpr size_t shortest_conditional_jump = 1 * mebibyte;
    /// How far a call of ARM64 reaches, in bytes. x64 reaches further.
    inline constexpr size_t shortest_call = 128 * mebibyte;
    /// The largest stack of one function that `asmjit` can make on ARM64, in bytes.
    inline constexpr size_t smallest_maximum_frame_size = 16 * mebibyte;

    static_assert(host_stack_size + reserved_stack_size < smallest_thread_stack_size, "There is no stack left for Shade.");
    static_assert(guard_stack_size < host_stack_size, "The end of the stack would always be in the part for Shade.");
    static_assert(maximum_temporary_slot_size < maximum_slots_size, "A temporary place would not fit on the stack.");
    static_assert(maximum_macro_slots_size < maximum_stack_size, "A function with macros would not fit on the stack.");
    static_assert(maximum_replacing_stack_size < maximum_slots_size, "A function with replaced calls would need all of the stack.");
    static_assert(maximum_function_size * maximum_code_size_per_instruction <= shortest_conditional_jump, "A jump in the largest function would not reach its target on every platform.");
    static_assert(maximum_program_size * maximum_code_size_per_instruction <= shortest_call, "A call in the largest program would not reach its function on every platform.");
    static_assert(maximum_direct_parameter_count < maximum_machine_parameter_count, "There is no room for the object of a function value.");
    static_assert(maximum_c_value_count <= maximum_machine_parameter_count, "A call of a C function would have more values than the machine layer can pass.");
    static_assert(maximum_function_size <= maximum_program_size, "The largest function must fit in a program.");
    static_assert(maximum_slots_size + reserved_stack_size <= smallest_maximum_frame_size, "The stack of the largest function would not be possible on every platform.");
} // shade::limits

#endif //SHADE_LIMITS_HPP
