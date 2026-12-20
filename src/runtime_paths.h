#pragma once

#include <filesystem>
#include <string>

#include <raylib.h>

inline std::string RuntimePath(const std::filesystem::path& path) {
    static const std::filesystem::path directory = GetApplicationDirectory();
    return (directory / path).generic_string();
}
