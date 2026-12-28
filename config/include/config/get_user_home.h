// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#pragma once

#include <filesystem>
#include <string_view>

/// @brief Finds a named account's home directory or returns an empty path.
std::filesystem::path get_user_home(std::string_view user);
