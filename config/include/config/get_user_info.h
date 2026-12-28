// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#pragma once

#include <filesystem>
#include <string>
#include <string_view>

/// @brief Home directory and full name recorded for a system account.
struct UserInfo
{
    std::filesystem::path home;
    std::string           real_name;
};

/// @brief Looks up a named account, leaving unavailable fields empty.
UserInfo get_user_info(std::string_view user);
