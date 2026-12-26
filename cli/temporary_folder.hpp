//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_TEMPORARY_FOLDER_HPP
#define SHADE_TEMPORARY_FOLDER_HPP

#include <filesystem>

namespace shade {
    /// A new folder that is removed with everything in it when the object is destroyed.
    class temporary_folder {
        private:
            std::filesystem::path p_path;

        public:
            explicit temporary_folder(const std::filesystem::path &parent);
            temporary_folder(const temporary_folder &) = delete;
            temporary_folder &operator=(const temporary_folder &) = delete;
            ~temporary_folder();

            /// Empty if the folder could not be made.
            [[nodiscard]] const std::filesystem::path &get_path() const;
    };
} // shade

#endif //SHADE_TEMPORARY_FOLDER_HPP
