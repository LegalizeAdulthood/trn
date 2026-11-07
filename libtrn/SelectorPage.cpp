/* SelectorPage.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/SelectorPage.h>

#include "rt-page-internal.h"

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

/// @brief Initializes selection page parameters.
///
/// This function calculates and sets the maximum number of lines (`max_line_cnt`) and the maximum
/// number of selectable items per page (`max_per_page`) based on terminal dimensions and selection
/// mode. It also initializes the selection character set and resets the current page object and item counts.
///
/// @globals
/// - g_tc_LINES, g_tc_COLS, g_mouse_bar_width: Read for terminal dimensions.
/// - g_sel.group_listing: Read to exclude the group-listing command character.
/// - g_use_sel_num: Read to choose numeric or character-based capacity.
/// @note Reads SELECTCHARS for the selection character set.
///
void SelectorPage::init()
{
    max_line_cnt = g_tc_LINES - (g_tc_COLS - g_mouse.bar_width < 50 ? 6 : 5);
    chars = get_env_var("SELECTCHARS", SELECTION_CHARS);
    if (g_sel.group_listing)
    {
        chars.erase(std::remove(chars.begin(), chars.end(), 'l'), chars.end());
        if (chars.empty())
        {
            chars = "1234567890";
        }
    }
    // The numeric option of up to 99 lines will require many adaptations
    // to be able to switch from a large numeric page (more than
    // chars.size() lines) to an alphanumeric page. XXX
    //
    if (g_use_sel_num)
    {
        max_per_page = 99;
    }
    else
    {
        max_per_page = static_cast<int>(chars.size());
    }
    max_per_page = std::min(max_per_page, static_cast<int>(MAX_SEL));
    max_per_page = std::min(max_per_page, max_line_cnt);
    page_obj_cnt = 0;
    page_item_cnt = 0;
}

/// @brief Sets the selection to the first included object for the current mode.
///
/// This function attempts to set the current selection page pointer to the
/// first object that is marked as included (e.g., group, article, subject,
/// etc.) for the current selection mode. If the selection is already at the
/// first included object, no change is made. Returns true if the selection
/// was changed, otherwise false.
///
/// @globals
/// - g_sel.mode: Read to select the active population.
/// - g_multircs, g_ng_order.order, g_add_groups, g_univ.items: Read through catalog helpers.
/// - g_art_order.ptr_list, g_subj.first: Read for article and subject traversal.
///
bool SelectorPage::first_page()
{
    prior_obj_cnt = 0;

    switch (g_sel.mode)
    {
    case SM_MULTIRC:
    {
        for (Multirc *mp = multirc_low(); mp; mp = multirc_next(mp))
        {
            if (mp->m_flags & MF_INCLUDED)
            {
                if (page_mrc != mp)
                {
                    page_mrc = mp;
                    return true;
                }
                break;
            }
        }
        break;
    }

    case SM_NEWSGROUP:
    {
        for (NewsgroupData *np = g_ng_order.first(); np; np = newsgroup_next(np))
        {
            if (np->m_flags & NF_INCLUDED)
            {
                if (page_ngd != np)
                {
                    page_ngd = np;
                    return true;
                }
                break;
            }
        }
        break;
    }

    case SM_ADD_GROUP:
    {
        for (AddGroupIndex index : g_add_groups.indices())
        {
            if (g_add_groups[index].m_flags & AGF_INCLUDED)
            {
                if (page_grp != index)
                {
                    page_grp = index;
                    return true;
                }
                break;
            }
        }
        break;
    }

    case SM_UNIVERSAL:
    {
        for (UniversalItem &item : univ_items())
        {
            if (item.m_flags & UF_INCLUDED)
            {
                if (page_univ_index != univ_index(&item))
                {
                    page_univ_index = univ_index(&item);
                    return true;
                }
                break;
            }
        }
        break;
    }

    case SM_OPTIONS:
    {
        if (page_op != 1)
        {
            page_op = 1;
            return true;
        }
        break;
    }

    case SM_ARTICLE:
    {
        Article **limit = g_art_order.end();
        for (Article **app = g_art_order.begin(); app < limit; app++)
        {
            if ((*app)->m_flags & AF_INCLUDED)
            {
                if (page_art != app)
                {
                    page_art = app;
                    return true;
                }
                break;
            }
        }
        break;
    }

    default:
    {
        for (Subject *sp = g_subj.first; sp; sp = sp->m_next)
        {
            if (sp->m_flags & SF_INCLUDED)
            {
                if (page_subj != sp)
                {
                    page_subj = sp;
                    return true;
                }
                break;
            }
        }
        break;
    }
    }
    return false;
}

/// @brief Finds the selector item index corresponding to a given screen line.
///
/// This function searches through the current page's selector items to find
/// the index of the item whose display line is just above or equal to the
/// specified y-coordinate. If no item is above y, returns 0.
///
/// Reads only this page's item lines and item count; no external state.
///
/// @param y The screen line number to locate.
/// @return The index of the selector item corresponding to the given line.
///
int SelectorPage::find_line(int y)
{
    int i;
    for (i = 0; i < page_item_cnt; i++)
    {
        if (items[i].line > y)
        {
            break;
        }
    }
    if (i > 0)
    {
        i--;
    }
    return i;
}

/// @brief Sets the selection to the last included object for the current mode.
///
/// This function attempts to set the current selection page pointer to the
/// last object that is marked as included (e.g., group, article, subject,
/// etc.) for the current selection mode. It temporarily clears the current
/// page pointer, calls prev_page() to move to the last page, and restores
/// the pointer if no change occurred. Returns true if the selection was
/// changed, otherwise false.
///
/// @globals
/// - g_sel, g_obj_count: Read for selector mode, policy, and option count.
/// - g_art_order.ptr_list: Read to locate the end of article order.
/// @note prev_page retains its catalog, inclusion, and display-policy dependencies.
///
bool SelectorPage::last_page()
{
    prior_obj_cnt = total_obj_cnt;

    switch (g_sel.mode)
    {
    case SM_MULTIRC:
    {
        Multirc *mp = page_mrc;
        page_mrc = nullptr;
        if (!prev_page())
        {
            page_mrc = mp;
        }
        else if (mp != page_mrc)
        {
            return true;
        }
        break;
    }

    case SM_NEWSGROUP:
    {
        NewsgroupData *np = page_ngd;
        page_ngd = nullptr;
        if (!prev_page())
        {
            page_ngd = np;
        }
        else if (np != page_ngd)
        {
            return true;
        }
        break;
    }

    case SM_ADD_GROUP:
    {
        const AddGroupIndex gp = page_grp;
        page_grp = AddGroupIndex::NONE;
        if (!prev_page())
        {
            page_grp = gp;
        }
        else if (gp != page_grp)
        {
            return true;
        }
        break;
    }

    case SM_UNIVERSAL:
    {
        const UniversalItemIndex ui = page_univ_index;
        page_univ_index = {};
        if (!prev_page())
        {
            page_univ_index = ui;
        }
        else if (ui != page_univ_index)
        {
            return true;
        }
        break;
    }

    case SM_OPTIONS:
    {
        int op = page_op;
        page_op = g_obj_count.value_of() + 1;
        if (!prev_page())
        {
            page_op = op;
        }
        else if (op != page_op)
        {
            return true;
        }
        break;
    }

    case SM_ARTICLE:
    {
        Article **app = page_art;
        page_art = g_art_order.end();
        if (!prev_page())
        {
            page_art = app;
        }
        else if (app != page_art)
        {
            return true;
        }
        break;
    }

    default:
    {
        Subject *sp = page_subj;
        page_subj = nullptr;
        if (!prev_page())
        {
            page_subj = sp;
        }
        else if (sp != page_subj)
        {
            return true;
        }
        break;
    }
    }
    return false;
}

/// @brief Advances the selection to the next page of included objects.
///
/// This function updates the current selection page pointer to the next set
/// of included objects for the current selection mode (e.g., group, article,
/// subject, etc.), if available. It also increments the count of prior
/// objects by the number of objects on the current page. Returns true if the
/// selection was advanced, otherwise false.
///
/// @globals
/// - g_sel.mode: Selects the population whose next anchor is used.
/// - g_obj_count: Bounds the next option page.
/// - g_art_order.ptr_list: Bounds the next article page via g_art_order.end().
///
bool SelectorPage::next_page()
{
    if (!total_obj_cnt || prior_obj_cnt + page_obj_cnt >= total_obj_cnt)
    {
        return false;
    }
    switch (g_sel.mode)
    {
    case SM_MULTIRC:
    {
        if (next_mrc)
        {
            page_mrc = next_mrc;
            prior_obj_cnt += page_obj_cnt;
            return true;
        }
        break;
    }

    case SM_NEWSGROUP:
    {
        if (next_ngd)
        {
            page_ngd = next_ngd;
            prior_obj_cnt += page_obj_cnt;
            return true;
        }
        break;
    }

    case SM_ADD_GROUP:
    {
        if (next_grp != AddGroupIndex::NONE)
        {
            page_grp = next_grp;
            prior_obj_cnt += page_obj_cnt;
            return true;
        }
        break;
    }

    case SM_UNIVERSAL:
    {
        if (next_univ_index)
        {
            page_univ_index = next_univ_index;
            prior_obj_cnt += page_obj_cnt;
            return true;
        }
        break;
    }

    case SM_OPTIONS:
    {
        if (next_op <= g_obj_count.value_of())
        {
            page_op = next_op;
            prior_obj_cnt += page_obj_cnt;
            return true;
        }
        break;
    }

    case SM_ARTICLE:
    {
        if (next_art < g_art_order.end())
        {
            page_art = next_art;
            prior_obj_cnt += page_obj_cnt;
            return true;
        }
        break;
    }

    default:
    {
        if (next_subj)
        {
            page_subj = next_subj;
            prior_obj_cnt += page_obj_cnt;
            return true;
        }
        break;
    }
    }
    return false;
}

/// @brief Moves the selection to the previous page of included objects.
///
/// This function scans backward through the included objects for the current
/// selection mode (e.g., group, article, subject, etc.), updating the current
/// selection page pointer to the start of the previous page if possible. It
/// decrements the count of prior objects as it moves back. Returns true if the
/// selection was moved to a previous page, otherwise false.
///
/// @globals
/// - g_sel: Read for the active mode and selection policy.
/// - g_multircs, g_ng_order.order, g_add_groups, g_univ.items: Read through catalog helpers.
/// - g_opt_edit.flags, g_art_order.ptr_list, g_subj.first, g_subj.last: Read for included entries and
/// traversal.
/// - g_tc_COLS, g_sel_art_display_mode, g_sel_art_display_mode_index: Read by line-count helpers.
///
bool SelectorPage::prev_page()
{
    int item_cnt = 0;

    // Scan the items in reverse to go back a page
    switch (g_sel.mode)
    {
    case SM_MULTIRC:
    {
        Multirc *mp = page_mrc;
        Multirc *page_mp = page_mrc;

        if (!mp)
        {
            mp = multirc_high();
        }
        else
        {
            mp = multirc_prev(multirc_ptr(mp->m_num));
        }
        while (mp)
        {
            if (mp->m_flags & MF_INCLUDED)
            {
                page_mp = mp;
                prior_obj_cnt--;
                if (++item_cnt >= max_per_page)
                {
                    break;
                }
            }
            mp = multirc_prev(mp);
        }
        if (page_mrc != page_mp)
        {
            page_mrc = page_mp;
            return true;
        }
        break;
    }

    case SM_NEWSGROUP:
    {
        NewsgroupData *np = page_ngd;
        NewsgroupData *page_np = page_ngd;

        if (!np)
        {
            np = g_ng_order.last();
        }
        else
        {
            np = newsgroup_prev(np);
        }
        while (np)
        {
            if (np->m_flags & NF_INCLUDED)
            {
                page_np = np;
                prior_obj_cnt--;
                if (++item_cnt >= max_per_page)
                {
                    break;
                }
            }
            np = newsgroup_prev(np);
        }
        if (page_ngd != page_np)
        {
            page_ngd = page_np;
            return true;
        }
        break;
    }

    case SM_ADD_GROUP:
    {
        AddGroupIndex gp = page_grp;
        AddGroupIndex page_gp = page_grp;

        if (gp == AddGroupIndex::NONE)
        {
            gp = g_add_groups.last();
        }
        else
        {
            gp = g_add_groups.prev(gp);
        }
        while (gp != AddGroupIndex::NONE)
        {
            if (g_add_groups[gp].m_flags & AGF_INCLUDED)
            {
                page_gp = gp;
                prior_obj_cnt--;
                if (++item_cnt >= max_per_page)
                {
                    break;
                }
            }
            gp = g_add_groups.prev(gp);
        }
        if (page_grp != page_gp)
        {
            page_grp = page_gp;
            return true;
        }
        break;
    }

    case SM_UNIVERSAL:
    {
        UniversalItem     *ui = g_univ.item(page_univ_index);
        UniversalItemIndex page_ui = page_univ_index;

        if (!ui)
        {
            ui = g_univ.last_item();
        }
        else
        {
            ui = g_univ.prev_item(ui);
        }
        while (ui)
        {
            if (ui->m_flags & UF_INCLUDED)
            {
                page_ui = univ_index(ui);
                prior_obj_cnt--;
                if (++item_cnt >= max_per_page)
                {
                    break;
                }
            }
            ui = g_univ.prev_item(ui);
        }
        if (page_univ_index != page_ui)
        {
            page_univ_index = page_ui;
            return true;
        }
        break;
    }

    case SM_OPTIONS:
    {
        int op = page_op;
        int pg_op = page_op;

        while (--op > 0)
        {
            if (g_opt_edit.flags[op] & OF_INCLUDED)
            {
                pg_op = op;
                prior_obj_cnt--;
                if (++item_cnt >= max_per_page)
                {
                    break;
                }
            }
        }
        if (page_op != pg_op)
        {
            page_op = pg_op;
            return true;
        }
        break;
    }

    case SM_ARTICLE:
    {
        Article **page_app = page_art;

        for (Article **app = page_art; app > g_art_order.begin();)
        {
            --app;
            if ((*app)->m_flags & AF_INCLUDED)
            {
                page_app = app;
                prior_obj_cnt--;
                if (++item_cnt >= max_per_page)
                {
                    break;
                }
            }
        }
        if (page_art != page_app)
        {
            page_art = page_app;
            return true;
        }
    }

    default:
    {
        Subject *page_sp = page_subj;
        int      line_cnt;

        int line = 2;
        for (Subject *sp = (!page_sp ? g_subj.last : page_sp->m_prev); sp; sp = sp->m_prev)
        {
            int item_arts = sp->m_misc;
            if (g_sel.mode == SM_THREAD)
            {
                while (Subject *prev = sp->prev_in_thread())
                {
                    sp = prev;
                    item_arts += sp->m_misc;
                }
                line_cnt = count_thread_lines(sp, (int *) nullptr);
            }
            else
            {
                line_cnt = count_subject_lines(sp, (int *) nullptr);
            }
            if (!(sp->m_flags & SF_INCLUDED) || !line_cnt)
            {
                continue;
            }
            line_cnt = std::min(line_cnt, max_line_cnt);
            line += line_cnt;
            if (line > max_line_cnt + 2)
            {
                sp = page_sp;
                break;
            }
            prior_obj_cnt -= item_arts;
            page_sp = sp;
            if (++item_cnt >= max_per_page)
            {
                break;
            }
        }
        if (page_subj != page_sp)
        {
            page_subj = (page_sp ? page_sp : g_subj.first);
            return true;
        }
        break;
    }
    }
    return false;
}
