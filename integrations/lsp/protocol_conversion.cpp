//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "protocol_conversion.hpp"

#include <format>
#include <utility>

#include <compiler/frontend/source/source_finder.hpp>
#include <shared/spelling.hpp>

namespace shade {
    namespace {
        /// `TextDocumentSyncKind.Full` of the protocol.
        constexpr int complete_text_synchronization = 1;

        /// Returns `nullptr` if the value is not an object, or does not have the field.
        const nlohmann::json *find_field(const nlohmann::json &value, const std::string_view name) {
            const auto field = value.find(name);

            return field != value.end() ? &*field : nullptr;
        }

        std::optional<uint32_t> get_number(const nlohmann::json &value, const std::string_view name) {
            const auto *const field = find_field(value, name);

            if (field == nullptr || !field->is_number_integer()) {
                return std::nullopt;
            }

            //a number above the largest signed one would become negative
            const bool is_in_range = field->is_number_unsigned() ? std::in_range<uint32_t>(field->get<uint64_t>()) : std::in_range<uint32_t>(field->get<int64_t>());

            return is_in_range ? std::optional(field->get<uint32_t>()) : std::nullopt;
        }

        std::filesystem::path get_path_setting(const nlohmann::json &value, const std::string_view name, const std::filesystem::path &workspace_folder) {
            const auto *const field = find_field(value, name);
            const auto *const text = field != nullptr ? field->get_ptr<const std::string *>() : nullptr;

            if (text == nullptr || text->empty()) {
                return {};
            }

            //an absolute path replaces the folder in front of it
            return workspace_folder / source_finder::get_path(*text);
        }

        nlohmann::json from_diagnostic(const editor_diagnostic &diagnostic, const uri_function &get_uri) {
            nlohmann::json result = {
                {"range", protocol_conversion::from_range(diagnostic.range)},
                {"severity", std::to_underlying(diagnostic.severity)},
                {"source", "shade"},
                {"message", diagnostic.message}
            };

            if (diagnostic.related) {
                const nlohmann::json related = {
                    {"location", protocol_conversion::from_location(diagnostic.related->place, get_uri)},
                    {"message", diagnostic.related->message}
                };
                result["relatedInformation"] = nlohmann::json::array({related});
            }

            return result;
        }

        nlohmann::json from_signature(const call_signature &signature) {
            auto parameters = nlohmann::json::array();

            for (const auto &parameter : signature.parameters) {
                parameters.push_back(nlohmann::json::object({{"label", parameter}}));
            }

            return {
                {"label", signature.text},
                {"parameters", std::move(parameters)}
            };
        }
    }

    nlohmann::json protocol_conversion::from_position(const editor_position &position) {
        return {
            {"line", position.line},
            {"character", position.character}
        };
    }

    nlohmann::json protocol_conversion::from_range(const editor_range &range) {
        return {
            {"start", from_position(range.start)},
            {"end", from_position(range.end)}
        };
    }

    nlohmann::json protocol_conversion::from_location(const file_range &location, const uri_function &get_uri) {
        return {
            {"uri", get_uri(location.path)},
            {"range", from_range(location.range)}
        };
    }

    nlohmann::json protocol_conversion::from_diagnostics(const file_diagnostics &diagnostics, const uri_function &get_uri, const std::optional<int64_t> version) {
        auto list = nlohmann::json::array();

        for (const auto &diagnostic : diagnostics.diagnostics) {
            list.push_back(from_diagnostic(diagnostic, get_uri));
        }

        nlohmann::json result = {
            {"uri", get_uri(diagnostics.path)},
            {"diagnostics", std::move(list)}
        };

        if (version) {
            result["version"] = *version;
        }

        return result;
    }

    nlohmann::json protocol_conversion::from_outline(const std::vector<outline_item> &outline) {
        auto result = nlohmann::json::array();

        for (const auto &item : outline) {
            result.push_back({
                {"name", item.name},
                {"detail", item.detail},
                {"kind", std::to_underlying(item.kind)},
                {"range", from_range(item.range)},
                {"selectionRange", from_range(item.name_range)},
                {"children", from_outline(item.children)}
            });
        }

        return result;
    }

    nlohmann::json protocol_conversion::from_hover(const std::string_view declaration, const editor_range &range) {
        const nlohmann::json contents = {
            {"kind", "markdown"},
            {"value", std::format("```shade\n{}\n```", declaration)}
        };

        return {
            {"contents", contents},
            {"range", from_range(range)}
        };
    }

    nlohmann::json protocol_conversion::from_completion(const std::vector<completion_item> &items) {
        auto result = nlohmann::json::array();

        for (const auto &item : items) {
            result.push_back({
                {"label", item.name},
                {"kind", std::to_underlying(item.kind)},
                {"detail", item.detail}
            });
        }

        return result;
    }

    nlohmann::json protocol_conversion::from_signatures(const signature_list &list) {
        if (list.signatures.empty()) {
            return nullptr;
        }

        auto signatures = nlohmann::json::array();

        for (const auto &signature : list.signatures) {
            signatures.push_back(from_signature(signature));
        }

        return {
            {"signatures", std::move(signatures)},
            {"activeSignature", list.active_signature},
            {"activeParameter", list.active_parameter}
        };
    }

    std::optional<editor_position> protocol_conversion::get_position(const nlohmann::json &params) {
        const auto *const position = find_field(params, "position");

        if (position == nullptr) {
            return std::nullopt;
        }

        const auto line = get_number(*position, "line");
        const auto character = get_number(*position, "character");

        if (!line || !character) {
            return std::nullopt;
        }

        return editor_position{.line = *line, .character = *character};
    }

    server_settings protocol_conversion::get_settings(const nlohmann::json &value, const std::filesystem::path &workspace_folder) {
        return {.lib_folder = get_path_setting(value, "libFolder", workspace_folder)};
    }

    nlohmann::json protocol_conversion::get_capabilities() {
        const nlohmann::json capabilities = {
            {"textDocumentSync", {{"openClose", true}, {"change", complete_text_synchronization}}},
            {"documentSymbolProvider", true},
            {"definitionProvider", true},
            {"hoverProvider", true},
            {"completionProvider", nlohmann::json::object({{"triggerCharacters", nlohmann::json::array({spelling::structs::member_access, spelling::modules::module_separator.substr(0, 1)})}})},
            {"signatureHelpProvider", nlohmann::json::object({{"triggerCharacters", nlohmann::json::array({spelling::functions::begin_arguments, spelling::functions::func_argument_separator})}})}
        };

        return {
            {"capabilities", capabilities},
            {"serverInfo", nlohmann::json::object({{"name", "shade-lsp"}})}
        };
    }
} // shade
