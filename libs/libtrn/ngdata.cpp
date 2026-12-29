/* ngdata.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/ngdata.h>

#include <config/common.h>
#include <config/env.h>
#include <config/file_access.h>
#include <config/string_case_compare.h>
#include <trn/bits.h>
#include <trn/cache.h>
#include <trn/change_dir.h>
#include <trn/datasrc.h>
#include <trn/final.h>
#include <trn/head.h>
#include <trn/kfile.h>
#include <trn/ng.h>
#include <trn/nntp.h>
#include <trn/rcln.h>
#include <trn/rcstuff.h>
#include <trn/rt-select.h>
#include <trn/rthread.h>
#include <trn/scanart.h>
#include <trn/score.h>
#include <trn/size_cast.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>

#include <fmt/format.h>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

std::vector<NewsgroupData>   g_newsgroup_data;           // all newsgroup data
NewsgroupOrder               g_ng_order;
NewsgroupNum                 g_newsgroup_count{};        // all newsgroups in our current newsrc(s)
NewsgroupNum                 g_newsgroup_to_read{};      //
ArticleUnread                g_newsgroup_min_to_read{1}; // == TR_ONE or TR_NONE
NewsgroupData *g_newsgroup_ptr{};          // current newsgroup data ptr
NewsgroupData *g_current_newsgroup{};      // stable current newsgroup so we can ditz with g_ngptr
NewsgroupData *g_recent_newsgroup{};       // the prior newsgroup we visited
NewsgroupData *g_start_here{};             // set to the first newsgroup with unread news on startup
ArticleNum     g_abs_first{};              // 1st real article in current newsgroup
ArticleNum     g_first_art{};              // minimum unread article number in newsgroup
ArticleNum     g_last_art{};               // maximum article number in newsgroup
ArticleUnread  g_missing_count{};          // for reports on missing articles
std::string    g_moderated;                //
bool           g_redirected{};             //
std::string    g_redirected_to;            //
bool           g_threaded_group{};         //
NewsgroupData *g_ng_go_newsgroup_ptr{};    //
ArticleNum     g_ng_go_art_num{};          //
bool           g_novice_delays{true};      // +f
bool           g_in_ng{};                  // true if in a newsgroup


void newsgroup_data_init()
{
    g_ng_order.order.clear();
}

NewsgroupData *newsgroup_next(NewsgroupData *np)
{
    return np == nullptr ? nullptr : np->m_next;
}

NewsgroupData *newsgroup_prev(NewsgroupData *np)
{
    return np == nullptr ? nullptr : np->m_prev;
}

// set current newsgroup

void set_newsgroup(NewsgroupData *np)
{
    g_newsgroup_ptr = np;
    if (g_newsgroup_ptr)
    {
        set_newsgroup_name(g_newsgroup_ptr->rc_line());
    }
}

int access_newsgroup()
{
    ArticleNum old_first = g_newsgroup_ptr->m_abs_first;

    if (g_data_source->m_flags & DF_REMOTE)
    {
        int ret = nntp_group(g_newsgroup_name.c_str(),g_newsgroup_ptr);
        if (ret == -2)
        {
            return -2;
        }
        if (ret <= 0)
        {
            g_newsgroup_ptr->m_to_read = TR_BOGUS;
            return 0;
        }
        g_last_art = g_newsgroup_ptr->get_newsgroup_size();
        if (g_last_art < 0) // Impossible...
        {
            return 0;
        }
        g_abs_first = g_newsgroup_ptr->m_abs_first;
        if (g_abs_first > old_first)
        {
            g_newsgroup_ptr->check_expired(g_abs_first);
        }
    }
    else
    {
        if (!can_access(g_newsgroup_dir, FileAccess::READ_DIRECTORY))
        {
            if (!can_access(g_newsgroup_dir, FileAccess::EXISTS))
            {
                if (g_verbose)
                {
                    fmt::print("\nNewsgroup {} does not have a spool directory!\n", g_newsgroup_name);
                }
                else
                {
                    fmt::print("\nNo spool for {}!\n", g_newsgroup_name);
                }
                term_down(2);
            }
            else
            {
                if (g_verbose)
                {
                    fmt::print("\nNewsgroup {} is not currently accessible.\n", g_newsgroup_name);
                }
                else
                {
                    fmt::print("\n{} not readable.\n", g_newsgroup_name);
                }
                term_down(2);
            }
            // make this newsgroup temporarily invisible
            g_newsgroup_ptr->m_to_read = TR_NONE;
            return 0;
        }

        // chdir to newsgroup subdirectory
        if (change_dir(g_newsgroup_dir))
        {
            fmt::print("Can't chdir to directory {}\n", g_newsgroup_dir);
            return 0;
        }
        g_last_art = g_newsgroup_ptr->get_newsgroup_size();
        if (g_last_art < 0) // Impossible...
        {
            return 0;
        }
        g_abs_first = g_newsgroup_ptr->m_abs_first;
    }

    g_dm_count = 0;
    g_missing_count = 0;
    g_in_ng = true;                     // tell the world we are here

    build_cache();
    return 1;
}

void chdir_news_dir()
{
    if (change_dir(g_data_source->m_spool_dir.c_str()) ||
        (!(g_data_source->m_flags & DF_REMOTE) && change_dir(g_newsgroup_dir)))
    {
        fmt::print("Can't chdir to directory {}\n", g_newsgroup_dir);
        sig_catcher(0);
    }
}

void grow_newsgroup(ArticleNum new_last)
{
    g_force_grow = false;
    if (new_last > g_last_art)
    {
        ArticleNum tmpart = g_nav.target.num;
        g_newsgroup_ptr->m_to_read += (ArticleUnread)(new_last-g_last_art).value_of();
        ArticleNum tmpfirst = article_after(g_last_art);
        // Increase the size of article scan arrays.
        sa_grow(g_last_art,new_last);
        do
        {
            ++g_last_art;
            Article *const article = g_cache.ptr(g_last_art);
            article->m_flags |= AF_EXISTS | AF_UNREAD;
            if (!(g_data_source->m_flags & DF_REMOTE) &&
                !can_access(std::to_string(g_last_art.value_of()), FileAccess::EXISTS))
            {
                article->one_missing();
            }
        } while (g_last_art < new_last);
        thread_grow();
        // Score all new articles now just in case they weren't done above.
        g_scoring.fill_score_list(tmpfirst, new_last);
        const std::string message =
            g_verbose ? fmt::format("{} more article{} arrived -- processing memorized commands...\n\n",
                                    g_last_art.value_of() - tmpfirst.value_of() + 1,
                                    g_last_art > tmpfirst ? "s have" : " has")
                      : "More news -- auto-processing...\n\n";
        term_down(2);
        if (g_kill_store.state & KFS_NORMAL_LINES)
        {
            bool forcelast_save = g_force_last;
            Article *artp_save = g_nav.target.art;
            g_kill.kill_unwanted(tmpfirst, message, true);
            g_nav.target.art = artp_save;
            g_force_last = forcelast_save;
        }
        g_nav.target.num = tmpart;
    }
}

void newsgroup_skip()
{
    if (g_data_source->m_flags & DF_REMOTE)
    {
        clear();
        if (g_verbose)
        {
            fmt::print("Skipping unavailable article\n");
        }
        else
        {
            fmt::print("Skipping\n");
        }
        term_down(1);
        if (g_novice_delays)
        {
            pad(g_just_a_sec/3);
            std::this_thread::sleep_for(std::chrono::seconds{1});
        }
        g_nav.target.num = g_cache.next(g_nav.target.num);
        g_nav.target.art = g_cache.ptr(g_nav.target.num);
        do
        {
            // tries to grab PREFETCH_SIZE XHDRS, flagging missing articles
            prefetch_subj(g_nav.target.num);
            ArticleNum artnum = g_nav.target.num + ArticleNum{PREFETCH_SIZE - 1};
            artnum = std::min(artnum, g_last_art);
            while (g_nav.target.num <= artnum)
            {
                if (g_nav.target.art->m_flags & AF_EXISTS)
                {
                    return;
                }
                g_nav.target.num = g_cache.next(g_nav.target.num);
                g_nav.target.art = g_cache.ptr(g_nav.target.num);
            }
        } while (g_nav.target.num <= g_last_art);
    }
    else
    {
        if (errno != ENOENT)    // has it not been deleted?
        {
            clear();
            if (g_verbose)
            {
                fmt::print("\n(Article {} exists but is unreadable.)\n", g_nav.target.num.value_of());
            }
            else
            {
                fmt::print("\n({} unreadable.)\n", g_nav.target.num.value_of());
            }
            term_down(2);
            if (g_novice_delays)
            {
                pad(g_just_a_sec);
                std::this_thread::sleep_for(std::chrono::seconds{2});
            }
        }
        g_nav.target.next(g_sel.selected_only, false); // try next article
    }
}
