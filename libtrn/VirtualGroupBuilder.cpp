/* VirtualGroupBuilder.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/VirtualGroupBuilder.h>

#include "univ-private.h"
#include <algorithm>
#include <cassert>
#include <cctype>
#include <charconv>
#include <config/common.h>
#include <config/env.h>
#include <config/string_case_compare.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fmt/format.h>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <trn/cache.h>
#include <trn/final.h>
#include <trn/head.h>
#include <trn/help.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rcstuff.h>
#include <trn/rt-page.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/score.h>
#include <trn/string-algos.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/univ.h>
#include <trn/url.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>
#include <utility>

namespace fs = std::filesystem;

// mostly the same as the newsgroup stuff
void VirtualGroupBuilder::add_virtual_group(std::string_view grpname)
{
    if (grpname.data() == nullptr)
    {
        return;
    }

    // later check grpname for bad things?

    // perhaps leave if group has no unread, or other factor
    virt_pass_needed = true;
    UniversalVirtualGroup group{std::string{grpname}, 0, 0, UF_VG_NONE};
    if (use_min_score)
    {
        group.flags |= UF_VG_MIN_SCORE;
        group.min_score = min_score;
    }
    g_univ.add_virtual_group(std::move(group));
}

void VirtualGroupBuilder::vg_add_article(ArticleNum a)
{
    int score = g_scoring.score_art(a, false);
    if (use_min_score && (score < min_score))
    {
        return;
    }
    std::string subject = fetch_subj_copy(a);
    if (subject.empty())
    {
        return;
    }
    std::string from = prefetch_lines_copy(a, FROM_LINE);
    if (from.empty())
    {
        from = "<No Author>";
    }

    // later scan/replace bad characters

    // later consider author in description, scoring, etc.
    UniversalItem *ui = univ_add_virt_num({}, g_newsgroup_name, a);
    ui->m_score = score;
    UniversalVirtualArticle &article = ui->article();
    article.subj = subject;
    article.from = from;
}

void VirtualGroupBuilder::vg_add_group()
{
    // later: allow was-read articles, etc...
    for (ArticleNum a = g_cache.first(g_first_art); a <= g_last_art; a = g_cache.next(a))
    {
        if (!g_cache.unread(a))
        {
            continue;
        }
        // minimum score check
        vg_add_article(a);
    }
}

// LATER: allow the loop to be interrupted
void VirtualGroupBuilder::virt_pass()
{
    virt_pass(univ_visit_group);
}

// LATER: allow the loop to be interrupted
void VirtualGroupBuilder::virt_pass(UniversalGroupVisitor visit_group)
{
    virt_pass(visit_group, input_pending);
}

// LATER: allow the loop to be interrupted
void VirtualGroupBuilder::virt_pass(UniversalGroupVisitor visit_group, UniversalInputPending input_is_pending)
{
    g_univ_ng_virt_flag = true;
    virt_pass_needed = false;

    for (std::size_t position = 0; position < g_univ.items.size();)
    {
        if (input_is_pending != nullptr && input_is_pending())
        {
            // later consider cleaning up the remains
            break;
        }
        UniversalItem *ui = &g_univ.items[position];
        if (ui->m_state != UIS_NORMAL)
        {
            ++position;
            continue;
        }
        UniversalVirtualGroup *vgroup = std::get_if<UniversalVirtualGroup>(&ui->m_data);
        if (vgroup != nullptr)
        {
            if (vgroup->ng.empty())
            {
                ++position; // XXX whine
                continue;
            }
            const UniversalItemIndex current_index = univ_index(ui);
            const std::string        group_name = vgroup->ng;
            current_vg_ui_index = current_index;
            if (vgroup->flags & UF_VG_MIN_SCORE)
            {
                use_min_score = true;
                min_score = vgroup->min_score;
            }
            (void) visit_group(group_name);
            use_min_score = false;
            current_vg_ui_index = {};
            // later do something with return value
            if (const std::optional<std::size_t> next_position = g_univ.erase(current_index))
            {
                position = *next_position;
                continue;
            }
            ++position;
            continue;
        }

        const UniversalVirtualArticle *article = std::get_if<UniversalVirtualArticle>(&ui->m_data);
        if (article != nullptr)
        {
            // if article number is not set, visit newsgroup with callback
            // later also check for descriptions
            if ((article->num) && (!ui->m_desc.empty()))
            {
                ++position;
                continue;
            }
            if (!article->subj.empty())
            {
                ++position;
                continue;
            }
            const std::string group_name = article->ng;
            current_vg_ui_index = univ_index(ui);
            (void) visit_group(group_name);
            current_vg_ui_index = {};
            // later do something with return value
        }
        ++position;
    }
    current_vg_ui_index = {};
    g_univ_ng_virt_flag = false;
}
