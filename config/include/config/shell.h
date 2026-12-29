// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#pragma once

#include <string>
#include <string_view>

enum class ShellOutput
{
    INHERIT,
    DISCARD
};

int         launch_shell(const char *shell_path, const std::string &command_text, ShellOutput output);
std::string quote_shell_filename(std::string_view filename);
