/* trn/SelectorPolicy.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_SELECTOR_POLICY_H
#define TRN_SELECTOR_POLICY_H

#include <config/config2.h>
#include <trn/addng.h>

#include <string>
#include <string_view>

enum SelectionMode
{
    SM_MAGIC_NUMBER = 0, // Not sure what this mode value means?
    SM_THREAD,
    SM_SUBJECT,
    SM_ARTICLE,
    SM_NEWSGROUP,
    SM_ADD_GROUP,
    SM_MULTIRC,
    SM_OPTIONS,
    SM_UNIVERSAL
};

enum SelectionSortMode
{
    SS_MAGIC_NUMBER = 0, // Not sure what this mode value means?
    SS_DATE,
    SS_STRING,
    SS_AUTHOR,
    SS_COUNT,
    SS_NATURAL,
    SS_GROUPS,
    SS_LINES,
    // NOTE: The score order is still valid even without scoring enabled.
    // (The real order is then something like natural or date.)
    SS_SCORE
};

struct SelectorPolicy
{
    bool              rereading{};
    SelectionMode     mode{};
    SelectionMode     default_mode{SM_THREAD};
    SelectionMode     thread_mode{SM_THREAD};
    std::string_view  mode_string{};
    SelectionSortMode sort{};
    SelectionSortMode art_sort{SS_GROUPS};
    SelectionSortMode thread_sort{SS_DATE};
    SelectionSortMode newsgroup_sort{SS_NATURAL};
    std::string_view  sort_string{};
    int               direction{1};
    bool              exclusive{};
    AddGroupFlags     mask{AGF_SEL};
    bool              group_listing{};
    bool              selected_only{};
    SelectionSortMode add_group_sort{SS_NATURAL};
    SelectionSortMode universal_sort{SS_NATURAL};

    void        set_selector(SelectionMode smode, SelectionSortMode ssort);
    bool        set_sort(SelectionMode smode, char_int ch);
    bool        set_order(SelectionMode smode, std::string_view str);
    std::string get_order(SelectionMode smode);
};

#endif
