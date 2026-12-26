//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_DOCUMENT_URI_HPP
#define SHADE_DOCUMENT_URI_HPP

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace shade {
    /// Converts between the URI of a file, which the editor uses, and its path. See /docs/integrations/lsp.md#files-and-positions.
    class document_uri {
        public:
            /// Empty if it is not the URI of a file, such as that of a text that has never been saved. The result is not always the real path.
            static std::optional<std::filesystem::path> get_path(std::string_view uri);

            /// The path must be absolute.
            static std::string get_uri(const std::filesystem::path &path);
    };
} // shade

#endif //SHADE_DOCUMENT_URI_HPP
