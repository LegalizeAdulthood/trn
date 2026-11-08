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

void UniversalConfiguration::startup()
{
    // later: make user top file an option or environment variable?
    if (!univ_file_load("%+/univ/top", "Top Level", {}))
    {
        g_univ.open();
        g_univ.title = "Top Level";
        g_univ.fname = "%+/univ/usertop";

        // read in trn default top file
        (void) g_univ_loader.include_file("%X/sitetop"); // pure local
        bool sys_top_load = g_univ_loader.include_file("%X/trn4top");
        bool user_top_load = g_univ_loader.use_file("%+/univ/usertop", {});

        if (!(sys_top_load || user_top_load))
        {
            // last resort--all newsgroups
            g_univ.close();
            univ_mask_load("*", "All Newsgroups");
        }
        if (user_top_load)
        {
            user_top = true;
        }
    }
    else
    {
        user_top = true;
    }
    done_startup = true;
}

UniversalItem *univ_add_virt_num(std::string_view desc, std::string_view grp, ArticleNum art)
{
    UniversalItem           *ui = g_univ.add(UniversalVirtualArticle{}, desc);
    UniversalVirtualArticle &article = ui->article();
    article.ng.assign(grp);
    article.num = art;
    return ui;
}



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

void UniversalConfiguration::redo_file()
{
    const std::string tmp_fname = g_univ.fname;
    const std::string tmp_title = g_univ.title;
    const std::string tmp_label = g_univ.label;

    g_univ.close();
    if (g_univ.level)
    {
        (void)univ_file_load(tmp_fname, tmp_title, tmp_label);
    }
    else
    {
        startup();
    }
}

std::string UniversalConfiguration::edit_new_user_file()
{
    const fs::path user_top{file_exp("%+/univ/usertop")};

    // later, create a new user top file, and return its filename.
    // later perhaps ask whether to create or edit current file.
    // note: the user may need to restart in order to use the new file.
    //       (trn could do a univ_redofile, but it may be confusing.)
    //

    // if the file exists, do not create a new one
    std::FILE *fp = std::fopen(user_top.string().c_str(), "r");
    if (fp)
    {
        std::fclose(fp);
        return g_univ.fname; // as if this function was not called
    }

    std::error_code error;
    fs::create_directories(user_top.parent_path(), error);

    fp = std::fopen(user_top.string().c_str(), "w");
    if (!fp)
    {
        fmt::print("Could not create new user file.\n");
        fmt::print("Editing current system file\n");
        (void) get_anything();
        return g_univ.fname;
    }
    fmt::print(fp, "# User Toplevel (Universal Selector)\n");
    std::fclose(fp);
    fmt::print("New User Toplevel file created.\n");
    fmt::print("After editing this file, exit and restart trn to use it.\n");
    (void) get_anything();
    this->user_top = true; // do not overwrite this file
    return user_top.string();
}

// code adapted from edit_kfile in kfile.cpp
void UniversalConfiguration::edit()
{
    std::string filename;

    if (user_top || !(done_startup))
    {
        if (!g_univ.tmp_file.empty())
        {
            filename = g_univ.tmp_file;
        }
        else
        {
            filename = g_univ.fname;
        }
    }
    else
    {
        filename = edit_new_user_file();
    }

    // later consider directory push/pop pair around editing
    (void)edit_file(filename);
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
                ++position;             // XXX whine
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
            (void)visit_group(group_name);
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
            (void)visit_group(group_name);
            current_vg_ui_index = {};
            // later do something with return value
        }
        ++position;
    }
    current_vg_ui_index = {};
    g_univ_ng_virt_flag = false;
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
