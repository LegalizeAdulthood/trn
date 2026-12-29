/* only.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/only.h>

#include <config/common.h>
#include <trn/CompiledRegex.h>
#include <trn/final.h>
#include <trn/ngdata.h>
#include <trn/ngsrch.h>
#include <trn/trn.h>
#include <trn/util.h>

#include <fmt/format.h>

#include <string>
#include <string_view>

NewsgroupRestrictions g_only;
char g_empty_only_char{'o'};

void only_init()
{
}

void end_only()
{
    if (g_only.max_to_do) // did they specify newsgroup(s)
    {
        if (g_verbose)
        {
            g_msg = fmt::format("Restriction {}{} removed.", g_only.to_do[0], g_only.max_to_do > 1 ? ", etc." : "");
        }
        else
        {
            g_msg = "Exiting \"only\".";
        }
        g_only.clear_active();
        g_newsgroup_min_to_read = 1;
    }
}

void pop_only()
{
    ArticleUnread save_ng_min_toread = g_newsgroup_min_to_read;

    end_only();

    g_only.restore_saved();

    g_newsgroup_min_to_read = save_ng_min_toread;
}
