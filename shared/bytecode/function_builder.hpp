//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_BUILDER_HPP
#define SHADE_FUNCTION_BUILDER_HPP

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "bytecode_function.hpp"
#include "bytecode_number.hpp"
#include "bytecode_program.hpp"
#include "bytecode_type.hpp"
#include "code_place.hpp"
#include "function_signature.hpp"
#include "instruction_writer.hpp"
#include "instructions/block_end_instructions.hpp"
#include "instructions/call_instructions.hpp"
#include "instructions/check_instructions.hpp"
#include "instructions/comparison_instructions.hpp"
#include "instructions/constant_instructions.hpp"
#include "instructions/conversion_instructions.hpp"
#include "instructions/float_instructions.hpp"
#include "instructions/integer_instructions.hpp"
#include "instructions/memory_instructions.hpp"
#include "instructions/simd_instructions.hpp"
#include "list_storage.hpp"

namespace shade {
    /// Fills a function with blocks and instructions. The members give access to the instructions of each domain, as in `builder.integers.add(left, right)`.
    class function_builder {
        private:
            instruction_writer p_writer;
            /// `nullptr` if the lists of the function only have their own memory.
            list_storage *p_lists;

        public:
            constant_instructions constants;
            memory_instructions memory;
            integer_instructions integers;
            float_instructions floats;
            comparison_instructions comparisons;
            conversion_instructions conversions;
            simd_instructions simd;
            check_instructions checks;
            call_instructions calls;
            block_end_instructions block_ends;

            /// Adds a function without code to a program. A builder can then fill it.
            static function_number add_function(bytecode_program &program, const std::string &name, const function_signature &signature);

            /// The number of a signature for a call to an address. Two calls with the same signature share it.
            signature_number add_signature(const function_signature &signature);

            /// The function must be in the program already, with its signature. Adds the first block, with the parameters of the function and the object after them, and continues there. The storage is only used if `finish` is called at the end.
            function_builder(bytecode_program &program, function_number function, list_storage *lists = nullptr);

            //the domains refer to the writer in this object
            function_builder(const function_builder &) = delete;
            function_builder &operator=(const function_builder &) = delete;

            /// Adds an empty block. The next instructions still go to the current one.
            block_number add_block(const std::vector<bytecode_type> &parameter_types = {});
            [[nodiscard]] register_number get_parameter(block_number block, size_t index) const;

            /// The block that the next instructions are added to.
            [[nodiscard]] block_number get_block() const;
            void set_block(block_number block);

            /// Whether the current block has an instruction that ends it, so that nothing can be added anymore.
            [[nodiscard]] bool is_block_ended() const;

            /// The place where the next instruction goes.
            [[nodiscard]] code_place get_place() const;
            /// Adds the instructions of `emit_code` at a place where the code has already been. They may not end the block, and only use registers that have a value there.
            void insert_at(const code_place &place, const std::function<void()> &emit_code);

            slot_number add_slot(size_t size, size_t alignment);

            /// The position in the source of the next instructions.
            void set_position(const bytecode_position &position);

            [[nodiscard]] bytecode_type get_type(register_number value) const;

            /// Gives the lists of the function their final size, and their memory back to the storage. Nothing can be added after this.
            void finish();
    };
} // shade

#endif //SHADE_FUNCTION_BUILDER_HPP
