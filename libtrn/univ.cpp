/* univ.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

/* Universal selector
 *
 */

#include <trn/univ.h>

#include "univ-private.h"

#include <config/common.h>
#include <config/env.h>
#include <config/string_case_compare.h>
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
#include <trn/url.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>

#include <fmt/format.h>

#include <algorithm>
#include <cassert>
#include <charconv>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;

// TODO:
//
// Be friendlier when a file has no contents.
// Implement virtual groups (largely done)
// Help scan mode replacement
// Lots more to do...
//

bool g_univ_ng_virt_flag{};   // if true, we are in the "virtual group" second pass
bool g_univ_read_virt_flag{}; // if true, we are reading an article from a "virtual group"
bool g_univ_default_cmd{};    // "follow"-related stuff (virtual groups)
bool g_univ_follow{true};
bool g_univ_follow_temp{};

UniversalMenuContext g_univ;
UniversalMenuLoader  g_univ_loader;
VirtualGroupBuilder  g_vg_builder;

UniversalConfiguration g_univ_config;


void univ_init()
{
    g_univ.level = 0;
}

UniversalItems univ_items()
{
    return UniversalItems{g_univ.first_item()};
}

UniversalItems univ_items(UniversalItemIndex first)
{
    const std::size_t position = g_univ.position(first);
    return UniversalItems{position < g_univ.items.size() ? &g_univ.items[position] : nullptr};
}

UniversalItems univ_items(UniversalItem *first)
{
    return UniversalItems{first};
}

UniversalItemIndex univ_index(const UniversalItem *item)
{
    return item ? item->m_num : UniversalItemIndex{};
}

UniversalItem *univ_add_virt_num(std::string_view desc, std::string_view grp, ArticleNum art)
{
    UniversalItem           *ui = g_univ.add(UniversalVirtualArticle{}, desc);
    UniversalVirtualArticle &article = ui->article();
    article.ng.assign(grp);
    article.num = art;
    return ui;
}



// univ_DoMatch uses a modified Wildmat function which is
// based on Rich $alz's wildmat, reduced to the simple case of *
// and text.  The complete version can be found in wildmat.c.
//



// features to return later (?):
//   text files
//

// level generator
bool univ_file_load(std::string_view fname, std::string_view title, std::string_view label)
{
    g_univ.open();

    if (!fname.empty())
    {
        g_univ.fname = fname;
    }
    g_univ.title = title;
    if (!label.empty())
    {
        g_univ.label = label;
    }
    bool flag = !fname.empty() && g_univ_loader.use_file(fname, label);
    if (!flag)
    {
        g_univ.close();
    }
    if (g_int_count)
    {
        g_int_count = 0;
    }
    if (finput_pending(true))
    {
        // later, *maybe* eat input
    }
    return flag;
}

// level generator
void univ_mask_load(std::string_view mask, std::string_view title)
{
    g_univ.open();

    g_univ_loader.use_group_line(mask, 0);
    g_univ.title = title;
    if (g_int_count)
    {
        g_int_count = 0;
    }
}

// later use some internal pager
void univ_page_file(const fs::path &fname)
{
    if (fname.empty())
    {
        return;
    }

    const std::string command = fmt::format("{} {}", file_exp(get_env_var("HELPPAGER", get_env_var("PAGER", "more"))),
                                            file_exp(fname.generic_string()));
    term_down(3);
    reset_tty();                  // make sure tty is friendly
    do_shell(SH, command);        // invoke the shell
    no_echo();                   // and make terminal
    cr_mode();                   // unfriendly again
    // later: consider something else that will return the key, and
    //        returning different codes based on the key.
    //
    if (command.rfind("more ", 0) == 0)
    {
        get_anything();
    }
}

// virtual newsgroup second pass function
// called from within newsgroup
void univ_newsgroup_virtual()
{
    UniversalItem *current_vg_ui = g_univ.item(g_vg_builder.current_vg_ui_index);
    if (current_vg_ui == nullptr)
    {
        return;
    }

    if (std::holds_alternative<UniversalVirtualGroup>(current_vg_ui->m_data))
    {
        g_vg_builder.vg_add_group();
    }
    else if (std::holds_alternative<UniversalVirtualArticle>(current_vg_ui->m_data))
    {
        // get article number from message-id
    }

    // later, get subjects and article numbers when needed
    // also do things like check scores, add newsgroups, etc.
}

// returns do_newsgroup() value
int univ_visit_group_main(std::string_view gname)
{
    if (gname.empty())
    {
        return NG_ERROR;
    }
    const std::string group_name{gname};

    NewsgroupData *np = find_newsgroup(gname);
    if (!np)
    {
        fmt::print("Univ/Virt: newsgroup {} not found!", group_name);
        return NG_ERROR;
    }
    // unsubscribed, bogus, etc. groups are not visited
    if (np->m_to_read <= TR_UNSUB)
    {
      return NG_ERROR;
    }

    set_newsgroup(np);
    if (np != g_current_newsgroup)
    {
        // probably unnecessary...
        g_recent_newsgroup = g_current_newsgroup;
        g_current_newsgroup = np;
    }
    bool old_threaded = g_threaded_group;
    g_threaded_group = (g_use_threads && !(np->m_flags & NF_UNTHREADED));
    fmt::print("\nScanning newsgroup {}\n", group_name);
    int ret = do_newsgroup(std::string{});
    g_threaded_group = old_threaded;
    return ret;
}

// Help start

// later: add online help as a new item type, add appropriate item
//        to the new level
//
//int where;    // what context were we in--use later for key help?
void univ_help_main(HelpLocation where)
{
    g_univ.open();
    g_univ.title = "Extended Help";

    // first add help on current mode
    (void) g_univ.add(where, {});

    // later, do other mode sensitive stuff

    // site-specific help
    g_univ_loader.include_file("%X/sitehelp/top");

    // read in main help file
    g_univ.fname = "%X/HelpFiles/top";
    bool flag = g_univ_loader.use_file(g_univ.fname, g_univ.label);

    // later: if flag is not true, then add message?
}

void univ_help(HelpLocation where)
{
    univ_visit_help(where);     // push old selector info to stack
}
