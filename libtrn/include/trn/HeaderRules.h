/* trn/HeaderRules.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_HEADER_RULES_H
#define TRN_HEADER_RULES_H

#include <trn/HeaderTypes.h>

#include <array>
#include <string>
#include <string_view>
#include <vector>

struct HeaderRules
{
    void           init();
    void           clear();
    void           reset_user_types();
    void           set_custom(std::string_view header_name, HeaderLineType fallback);
    HeaderLineType set_line_type(std::string_view header_name);
    void           set(std::string_view s, HeaderTypeFlags flag, bool set_flag);

    // TODO: private
    void        set_list(HeaderTypeFlags flag, HeaderTypeFlags def_flag, std::string_view prefix_list);
    std::string hidden_list();
    std::string magic_list();

    HeaderType                  type[HEAD_LAST]{};
    HeaderLineType              type_idx[26]{};
    std::vector<UserHeaderType> user_type;
    std::array<int, 26>         user_type_index{};
    int                         user_type_count{};
    int                         user_type_max{};
};

#endif
