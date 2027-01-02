#the C++ side of the standard library. See /docs/runtime/standard-library.md
project(shade_std LANGUAGES CXX)

add_library(shade_std STATIC
        calendar.cpp
        calendar.hpp
        console_input.cpp
        console_input.hpp
        console_output.cpp
        console_output.hpp
        console_reader.hpp
        crypto_functions.cpp
        crypto_functions.hpp
        data_encryption.cpp
        data_encryption.hpp
        date_time.hpp
        date_time_text.cpp
        date_time_text.hpp
        digest.hpp
        error_codes.hpp
        error_report.cpp
        error_report.hpp
        file_error.cpp
        file_error.hpp
        file_functions.cpp
        file_functions.hpp
        file_time.hpp
        filesystem_functions.cpp
        filesystem_functions.hpp
        filesystem_operations.cpp
        filesystem_operations.hpp
        hashing_functions.cpp
        hashing_functions.hpp
        hex_text.cpp
        hex_text.hpp
        line_reader.cpp
        line_reader.hpp
        local_time.hpp
        math_functions.cpp
        math_functions.hpp
        open_file.cpp
        open_file.hpp
        open_file_list.cpp
        open_file_list.hpp
        password_hash.cpp
        password_hash.hpp
        path_text.cpp
        path_text.hpp
        random_functions.cpp
        random_functions.hpp
        secret_memory.cpp
        secret_memory.hpp
        standard_library.cpp
        standard_library.hpp
        system_crypto.hpp
        system_errors.cpp
        system_errors.hpp
        test_failure.hpp
        test_failures.cpp
        test_failures.hpp
        test_functions.cpp
        test_functions.hpp
        time_functions.cpp
        time_functions.hpp)
target_link_libraries(shade_std PUBLIC shade_runtime)

if (APPLE)
    target_sources(shade_std PRIVATE
            platform/macos/console_reader.cpp
            platform/macos/digest.cpp
            platform/macos/file_time.cpp
            platform/macos/local_time.cpp
            platform/macos/system_crypto.cpp)
elseif (WIN32)
    target_sources(shade_std PRIVATE
            platform/windows/console_reader.cpp
            platform/windows/digest.cpp
            platform/windows/file_time.cpp
            platform/windows/local_time.cpp
            platform/windows/system_crypto.cpp)
    target_link_libraries(shade_std PRIVATE bcrypt)
endif ()
