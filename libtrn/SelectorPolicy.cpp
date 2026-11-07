/* SelectorPolicy.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/SelectorPolicy.h>

#include <algorithm>
#include <cctype>
#include <config/common.h>
#include <config/env.h>
#include <cstdio>
#include <cstring>
#include <fmt/format.h>
#include <iterator>
#include <string>
#include <string_view>
#include <trn/addng.h>
#include <trn/cache.h>
#include <trn/color.h>
#include <trn/datasrc.h>
#include <trn/ngdata.h>
#include <trn/only.h>
#include <trn/opt.h>
#include <trn/OptionCatalog.h>
#include <trn/rcln.h>
#include <trn/rcstuff.h>
#include <trn/rt-page.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/rthread.h>
#include <trn/string-algos.h>
#include <trn/Subject.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/univ.h>
#include <trn/utf.h>
#include <trn/util.h>
#include <variant>

/// @brief Returns a string describing the current sort order.
///
/// This function temporarily switches to the specified selector mode,
/// formats a string describing the current sort order (including
/// direction), restores the previous mode, and returns the result.
///
/// @param smode The selector mode to describe.
/// @return String containing the sort order description.
///
/// @globals
/// - g_threaded_group: Read by set_selector to normalize thread-mode availability.
///
std::string SelectorPolicy::get_order(SelectionMode smode)
{
    SelectionMode save_sel_mode = mode;
    set_selector(smode, SS_MAGIC_NUMBER);
    std::string order = direction < 0 ? "reverse " : "";
    order += sort_string;
    mode = save_sel_mode;
    set_selector(SM_MAGIC_NUMBER, SS_MAGIC_NUMBER);
    return order;
}

/// @brief Sets the selection sort order for a given selection mode based on a string input.
///
/// If the string begins with 'r' or 'R', the sort order is set to reverse. The function
/// then determines the sort key character and adjusts its case to indicate direction.
/// The sort order is applied by calling SelectorPolicy::set_sort with the appropriate parameters.
///
/// @param smode The selection mode to set the sort order for.
/// @param str   The string specifying the sort order and direction.
/// @return      True if the sort order was set successfully, false otherwise.
///
/// @globals
/// - g_threaded_group: Read by set_selector through set_sort for thread-mode availability.
///
bool SelectorPolicy::set_order(SelectionMode smode, std::string_view str)
{
    bool reverse = false;

    if (!str.empty() && (str.front() == 'r' || str.front() == 'R'))
    {
        const std::size_t first_space = str.find(' ');
        str = first_space == std::string_view::npos ? std::string_view{} : str.substr(first_space);
        while (!str.empty() && str.front() == ' ')
        {
            str.remove_prefix(1);
        }
        reverse = true;
    }

    char ch = str.empty() ? '\0' : str.front();
    if (reverse)
    {
        ch = std::islower(ch) ? std::toupper(ch) : ch;
    }
    else
    {
        ch = std::isupper(ch) ? std::tolower(ch) : ch;
    }

    return set_sort(smode, ch);
}

/// @brief Sets the selection sort mode for a given selection mode and sort key character.
///
/// Determines the sort mode based on the provided character, sets the sort direction
/// according to the character's case, and applies the sort order by calling set_selector.
/// If the selection mode is changed during the process, it is restored to its previous value.
///
/// @param smode The selection mode to set the sort order for.
/// @param ch    The character specifying the sort key and direction.
/// @return      True if the sort order was set successfully, false otherwise.
///
/// @globals
/// - g_threaded_group: Read by set_selector to normalize thread-mode availability.
///
bool SelectorPolicy::set_sort(SelectionMode smode, char_int ch)
{
    SelectionMode     save_sel_mode = mode;
    SelectionSortMode ssort;

    switch (ch)
    {
    case 'd':
    case 'D':
        ssort = SS_DATE;
        break;

    case 's':
    case 'S':
        ssort = SS_STRING;
        break;

    case 'a':
    case 'A':
        ssort = SS_AUTHOR;
        break;

    case 'c':
    case 'C':
        ssort = SS_COUNT;
        break;

    case 'n':
    case 'N':
        ssort = SS_NATURAL;
        break;

    case 'g':
    case 'G':
        ssort = SS_GROUPS;
        break;

    case 'l':
    case 'L':
        ssort = SS_LINES;
        break;

    case 'p':
    case 'P':
        ssort = SS_SCORE;
        break;

    default:
        return false;
    }

    mode = smode;
    if (std::isupper(ch))
    {
        set_selector(SM_MAGIC_NUMBER, static_cast<SelectionSortMode>(-ssort));
    }
    else
    {
        set_selector(SM_MAGIC_NUMBER, ssort);
    }

    if (mode != save_sel_mode)
    {
        mode = save_sel_mode;
        set_selector(SM_MAGIC_NUMBER, SS_MAGIC_NUMBER);
    }
    return true;
}

/// @brief Sets the current selection mode and sort order for the selector.
///
/// Updates this policy's selection mode and sort order from the provided parameters.
/// If the sort mode is not specified, it uses the default for the current selection mode.
/// Also updates the sort direction, labels, and remembered mode-specific orders.
///
/// @param smode The selection mode to set.
/// @param ssort The sort mode to set. If zero, the default for the mode is used.
///
/// @globals
/// - g_threaded_group: Read to reject unavailable thread mode.
///
void SelectorPolicy::set_selector(SelectionMode smode, SelectionSortMode ssort)
{
    if (smode == SM_MAGIC_NUMBER)
    {
        if (mode == SM_SUBJECT)
        {
            mode = thread_mode;
        }
        smode = mode;
    }
    else
    {
        mode = smode;
    }
    if (!ssort)
    {
        switch (mode)
        {
        case SM_MULTIRC:
            ssort = SS_NATURAL;
            break;

        case SM_ADD_GROUP:
            ssort = add_group_sort;
            break;

        case SM_NEWSGROUP:
            ssort = newsgroup_sort;
            break;

        case SM_OPTIONS:
            ssort = SS_NATURAL;
            break;

        case SM_THREAD:
        case SM_SUBJECT:
            ssort = thread_sort;
            break;

        case SM_ARTICLE:
            ssort = art_sort;
            break;

        case SM_UNIVERSAL:
            ssort = universal_sort;
            break;
        }
    }
    if (ssort > SS_MAGIC_NUMBER)
    {
        direction = 1;
        sort = ssort;
    }
    else
    {
        direction = -1;
        sort = static_cast<SelectionSortMode>(-ssort);
    }

    if (mode == SM_THREAD && !g_threaded_group)
    {
        mode = SM_SUBJECT;
    }

    switch (mode)
    {
    case SM_MULTIRC:
        mode_string = "a newsrc group";
        break;

    case SM_ADD_GROUP:
        mode_string = group_listing ? "unsubscribed newsgroups" : "a newsgroup to add";
        add_group_sort = ssort;
        break;

    case SM_NEWSGROUP:
        mode_string = "a newsgroup";
        newsgroup_sort = ssort;
        break;

    case SM_OPTIONS:
        mode_string = "an option to change";
        break;

    case SM_UNIVERSAL:
        mode_string = "an item";
        universal_sort = ssort;
        break;

    case SM_THREAD:
        mode_string = "threads";
        thread_mode = smode;
        thread_sort = ssort;
        goto thread_subj_sort;

    case SM_SUBJECT:
        mode_string = "subjects";
        thread_mode = smode;
        thread_sort = ssort;
thread_subj_sort:
        if (sort == SS_AUTHOR || sort == SS_GROUPS || sort == SS_NATURAL)
        {
            sort = SS_DATE;
        }
        break;

    case SM_ARTICLE:
        mode_string = "articles";
        art_sort = ssort;
        if (sort == SS_COUNT)
        {
            sort = SS_DATE;
        }
        break;
    }

    switch (sort)
    {
    case SS_DATE:
        sort_string = "date";
        break;

    case SS_STRING:
        sort_string = mode == SM_ADD_GROUP || mode == SM_NEWSGROUP ? "group name" : "subject";
        break;

    case SS_AUTHOR:
        sort_string = "author";
        break;

    case SS_COUNT:
        sort_string = "count";
        break;

    case SS_LINES:
        sort_string = "lines";
        break;

    case SS_NATURAL:
        sort_string = "natural";
        break;

    case SS_GROUPS:
        if (mode == SM_NEWSGROUP)
        {
            sort_string = "group name";
        }
        else
        {
            sort_string = "SubjDate";
        }
        break;

    case SS_SCORE:
        sort_string = "points";
        break;
    }
}
