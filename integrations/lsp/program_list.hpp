//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_PROGRAM_LIST_HPP
#define SHADE_PROGRAM_LIST_HPP

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "editor_types.hpp"
#include "open_documents.hpp"
#include "program_analysis.hpp"

namespace shade {
    /// Decides which programs there are, which files belong to them, and which must be analyzed. See /docs/integrations/lsp.md#programs.
    class program_list {
        private:
            struct program {
                /// The real path.
                std::filesystem::path main_file;
                bool must_be_analyzed = true;
                /// Both are empty before the first analysis, and they are often the same.
                std::shared_ptr<program_analysis> last_analysis;
                std::shared_ptr<program_analysis> last_correct_analysis;

                [[nodiscard]] bool contains(const std::filesystem::path &path) const;
            };

            const open_documents &p_documents;
            std::filesystem::path p_default_lib_folder;
            server_settings p_settings;
            std::vector<program> p_programs;
            /// The texts of the mistakes in the compiler since the last `take_failures`.
            std::vector<std::string> p_failures;

            [[nodiscard]] bool has_program(const std::filesystem::path &path) const;

            void analyze(program &program);

            /// Gives every open file a program, and removes the programs of files that are not open any more.
            void update_programs();

        public:
            program_list(const open_documents &documents, const std::filesystem::path &default_lib_folder);

            /// Everything must be analyzed again.
            void set_settings(const server_settings &settings);

            /// The text of the file has changed.
            void mark(const std::filesystem::path &path);

            [[nodiscard]] bool must_be_analyzed() const;

            void analyze_all();

            /// The last analysis of the program with the file, and the last one without errors if that is another one. An analysis without definitions is left out if there is a better one. A program that is marked is analyzed first. Empty if the file has no program.
            std::vector<std::shared_ptr<program_analysis>> find(const std::filesystem::path &path);

            /// The last analysis of each program.
            [[nodiscard]] std::vector<std::shared_ptr<program_analysis>> get_last_analyses() const;

            std::vector<std::string> take_failures();
    };
} // shade

#endif //SHADE_PROGRAM_LIST_HPP
