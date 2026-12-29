// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#pragma once

#include <string>
#include <string_view>

// These operations apply to a single filename component.
std::string strip_bad_filename_chars(std::string_view filename);
void        trim_filename_end(std::string &filename);
bool        is_reserved_filename(std::string_view filename);
