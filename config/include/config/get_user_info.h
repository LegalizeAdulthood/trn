// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

/// @brief Login name, home directory, and full name of a system account.
struct UserInfo
{
    std::string           login;
    std::filesystem::path home;
    std::string           real_name;
};

using EnvironmentLookup = char *(const char *name);

/// @brief Returns the current OS account's login name.
std::string get_login_name();

/// @brief Looks up a named account, leaving unavailable fields empty.
UserInfo get_user_info(std::string_view user);

/// @brief Applies startup environment overrides and the native login fallback.
void resolve_startup_account(bool lax, std::string &login, std::string &home,
                             const std::function<EnvironmentLookup> &lookup);

/// @brief Reads native account details for startup. An empty login signals failure.
UserInfo get_startup_user_info(std::string_view login);

/// @brief Checks whether the process runs with native administrator privileges.
bool is_administrator();

/// @brief Checks whether the process runs as the configured news administrator.
bool is_news_administrator();
