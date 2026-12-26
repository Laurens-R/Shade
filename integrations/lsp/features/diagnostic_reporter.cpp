//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "diagnostic_reporter.hpp"

#include <algorithm>
#include <map>
#include <utility>

namespace shade {
    namespace {
        editor_diagnostic convert(program_analysis &analysis, const diagnostic &source, const editor_severity severity) {
            editor_diagnostic converted = {
                .range = analysis.get_token_place(source.position).range,
                .severity = severity,
                .message = source.message.to_std_string(),
                .related = std::nullopt
            };

            if (source.origin) {
                converted.related = related_place{.place = analysis.get_token_place(source.origin->position), .message = "In the generic code."};
            }

            return converted;
        }
    }

    std::vector<file_diagnostics> diagnostic_reporter::update(const std::vector<std::shared_ptr<program_analysis>> &analyses) {
        std::map<std::filesystem::path, std::vector<editor_diagnostic>> diagnostics_by_file;

        for (const auto &path : std::exchange(p_files_with_diagnostics, {})) {
            diagnostics_by_file[path] = {};
        }

        for (const auto &analysis : analyses) {
            const auto add = [&diagnostics_by_file, &analysis](const std::vector<diagnostic> &sources, const editor_severity severity) {
                for (const auto &source : sources) {
                    auto &diagnostics = diagnostics_by_file[analysis->get_path(source.position)];

                    //two programs can have the same file, and so the same error
                    if (auto converted = convert(*analysis, source, severity); !std::ranges::contains(diagnostics, converted)) {
                        diagnostics.push_back(std::move(converted));
                    }
                }
            };

            add(analysis->get_errors(), editor_severity::error);
            add(analysis->get_warnings(), editor_severity::warning);
        }

        std::vector<file_diagnostics> result;

        for (auto &[path, diagnostics] : diagnostics_by_file) {
            if (!diagnostics.empty()) {
                p_files_with_diagnostics.insert(path);
            }

            result.push_back({.path = path, .diagnostics = std::move(diagnostics)});
        }

        return result;
    }
} // shade
