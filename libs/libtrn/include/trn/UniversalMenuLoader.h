/* trn/UniversalMenuLoader.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_UNIVERSAL_MENU_LOADER_H
#define TRN_UNIVERSAL_MENU_LOADER_H

#include <string>
#include <string_view>

struct UniversalMenuLoader
{
    // TODO: private
    void use_pattern(std::string_view pattern, int type);
    void use_group_line(std::string_view line, int type);
    void do_line_ext1(std::string_view desc, std::string_view line);
    bool do_line(std::string_view line);
    bool use_file(std::string_view fname, std::string_view label);
    bool include_file(std::string_view fname);

    bool        begin_found{};
    std::string begin_label; // label to start working with
    std::string line_desc;   // description (printing name) of the entry
};

#endif
