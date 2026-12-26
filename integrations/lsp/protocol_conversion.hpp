//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_PROTOCOL_CONVERSION_HPP
#define SHADE_PROTOCOL_CONVERSION_HPP

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <vendor/nlohmann/json.hpp>

#include "editor_types.hpp"

namespace shade {
    /// Turns a path into a URI. An open file must keep the URI that the editor has used.
    using uri_function = std::function<std::string(const std::filesystem::path &)>;

    /// Converts between the structs of the server and the JSON of the protocol. No other class knows the names of the fields of these structs. JSON from the editor can have any shape, and never causes an exception. See /docs/integrations/lsp.md#json.
    class protocol_conversion {
        public:
            static nlohmann::json from_position(const editor_position &position);
            static nlohmann::json from_range(const editor_range &range);
            static nlohmann::json from_location(const file_range &location, const uri_function &get_uri);

            /// The parameters of `textDocument/publishDiagnostics`. Only an open file has a version.
            static nlohmann::json from_diagnostics(const file_diagnostics &diagnostics, const uri_function &get_uri, std::optional<int64_t> version);

            static nlohmann::json from_outline(const std::vector<outline_item> &outline);
            static nlohmann::json from_hover(std::string_view declaration, const editor_range &range);
            static nlohmann::json from_completion(const std::vector<completion_item> &items);

            /// Null if there are no signatures, because the protocol does not allow an empty list.
            static nlohmann::json from_signatures(const signature_list &list);

            /// The position in the parameters of a request. Empty if it is missing or not valid.
            static std::optional<editor_position> get_position(const nlohmann::json &params);

            /// A setting that is not a text, or that is empty, counts as left out. A relative path starts in the workspace folder.
            static server_settings get_settings(const nlohmann::json &value, const std::filesystem::path &workspace_folder);

            /// The result of `initialize`: what the server supports.
            static nlohmann::json get_capabilities();
    };
} // shade

#endif //SHADE_PROTOCOL_CONVERSION_HPP
