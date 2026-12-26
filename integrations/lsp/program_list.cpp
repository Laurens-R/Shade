//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "program_list.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include <compiler/frontend/compile_options.hpp>
#include <compiler/frontend/compiler_exception.hpp>

namespace shade {
    bool program_list::program::contains(const std::filesystem::path &path) const {
        const auto is_in = [&path](const std::shared_ptr<program_analysis> &analysis) {
            return analysis != nullptr && analysis->contains(path);
        };

        return main_file == path || is_in(last_analysis) || is_in(last_correct_analysis);
    }

    program_list::program_list(const open_documents &documents, const std::filesystem::path &default_lib_folder) : p_documents(documents), p_default_lib_folder(default_lib_folder) {
    }

    bool program_list::has_program(const std::filesystem::path &path) const {
        return std::ranges::any_of(p_programs, [&path](const program &program) { return program.contains(path); });
    }

    void program_list::analyze(program &program) {
        //first, so that a mistake in the compiler does not repeat itself until the text changes
        program.must_be_analyzed = false;

        compile_options options;
        options.stops_after_analysis = true;
        options.import_folder = p_settings.lib_folder.empty() ? p_default_lib_folder : p_settings.lib_folder;
        options.open_files = p_documents.get_texts();

        try {
            const auto analysis = std::make_shared<program_analysis>(program.main_file, options);
            program.last_analysis = analysis;

            if (analysis->get_errors().empty()) {
                program.last_correct_analysis = analysis;
            }
        } catch (const compiler_exception &exception) {
            p_failures.emplace_back(exception.what());
        }
    }

    void program_list::update_programs() {
        std::erase_if(p_programs, [this](const program &program) {
            return p_documents.find(program.main_file) == nullptr;
        });

        for (const auto &document : p_documents.get_all()) {
            if (!has_program(document.path)) {
                p_programs.push_back({.main_file = document.path});
                analyze(p_programs.back());
            }
        }

        //a file that was opened later can import the main file of an older program
        for (size_t index = 0; index < p_programs.size();) {
            const auto &program = p_programs[index];

            const bool is_needed = std::ranges::any_of(p_documents.get_all(), [this, &program](const open_document &document) {
                const bool is_in_other_program = std::ranges::any_of(p_programs, [&program, &document](const auto &other_program) {
                    return &other_program != &program && other_program.contains(document.path);
                });

                return program.contains(document.path) && !is_in_other_program;
            });

            if (is_needed) {
                ++index;
            } else {
                p_programs.erase(p_programs.begin() + static_cast<std::ptrdiff_t>(index));
            }
        }
    }

    void program_list::set_settings(const server_settings &settings) {
        p_settings = settings;
        p_programs.clear();
    }

    void program_list::mark(const std::filesystem::path &path) {
        const bool is_new_file = !has_program(path);

        for (auto &program : p_programs) {
            //an import that could not be found can be this file
            const bool can_need_file = is_new_file && program.last_analysis != program.last_correct_analysis;

            if (program.contains(path) || can_need_file) {
                program.must_be_analyzed = true;
            }
        }
    }

    bool program_list::must_be_analyzed() const {
        const bool has_marked_program = std::ranges::any_of(p_programs, &program::must_be_analyzed);

        const bool has_closed_program = std::ranges::any_of(p_programs, [this](const program &program) {
            return p_documents.find(program.main_file) == nullptr;
        });

        const bool has_new_file = std::ranges::any_of(p_documents.get_all(), [this](const open_document &document) {
            return !has_program(document.path);
        });

        return has_marked_program || has_closed_program || has_new_file;
    }

    void program_list::analyze_all() {
        for (auto &program : p_programs) {
            if (program.must_be_analyzed) {
                analyze(program);
            }
        }

        update_programs();
    }

    std::vector<std::shared_ptr<program_analysis>> program_list::find(const std::filesystem::path &path) {
        for (auto &program : p_programs) {
            if (program.must_be_analyzed && program.contains(path)) {
                analyze(program);
            }
        }

        if (!has_program(path)) {
            analyze_all();
        }

        const auto program = std::ranges::find_if(p_programs, [&path](const auto &candidate) { return candidate.contains(path); });
        std::vector<std::shared_ptr<program_analysis>> analyses;

        if (program == p_programs.end()) {
            return analyses;
        }

        const bool has_older_analysis = program->last_correct_analysis != nullptr && program->last_correct_analysis != program->last_analysis;

        if (program->last_analysis != nullptr && (!has_older_analysis || program->last_analysis->has_definitions())) {
            analyses.push_back(program->last_analysis);
        }

        if (has_older_analysis) {
            analyses.push_back(program->last_correct_analysis);
        }

        return analyses;
    }

    std::vector<std::shared_ptr<program_analysis>> program_list::get_last_analyses() const {
        std::vector<std::shared_ptr<program_analysis>> analyses;

        for (const auto &program : p_programs) {
            if (program.last_analysis != nullptr) {
                analyses.push_back(program.last_analysis);
            }
        }

        return analyses;
    }

    std::vector<std::string> program_list::take_failures() {
        return std::exchange(p_failures, {});
    }
} // shade
