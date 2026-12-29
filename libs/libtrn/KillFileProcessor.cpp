/* KillFileProcessor.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/KillFileProcessor.h>

#include "kfile-private.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <config/common.h>
#include <config/env.h>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fmt/format.h>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <trn/artsrch.h>
#include <trn/bits.h>
#include <trn/cache.h>
#include <trn/color.h>
#include <trn/hash.h>
#include <trn/kfile.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/ngstuff.h>
#include <trn/rcstuff.h>
#include <trn/rt-process.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/rthread.h>
#include <trn/string-algos.h>
#include <trn/Subject.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>
#include <vector>

namespace fs = std::filesystem;

static void mention(std::string_view str)
{
    if (g_verbose)
    {
        g_color.print(COLOR_NOTICE, str);
        newline();
    }
    else
    {
        std::putchar('.');
    }
    std::fflush(stdout);
}

static bool kill_file_junk(Article &article, int killmask)
{
    if ((article.m_flags & killmask) == AF_UNREAD)
    {
        article.set_read();
    }
    else if (article.m_flags & g_sel.mask)
    {
        article.m_flags &= ~static_cast<ArticleFlags>(g_sel.mask);
        if (!g_selected_count--)
        {
            g_selected_count = 0;
        }
    }
    return false;
}

static std::string_view skip_non_space_prefix(std::string_view text)
{
    const std::string_view::const_iterator first = std::find_if(text.begin(), text.end(), is_space);
    text.remove_prefix(static_cast<std::size_t>(first - text.begin()));
    return text;
}

int KillFileProcessor::do_file(std::FILE *kfp, int entering)
{
    bool first_time = (entering && !first);
    char last_kill_type = '\0';
    int  thread_kill_cnt = 0;
    int  thread_select_cnt = 0;

    g_nav.target.num = article_after(g_last_art);
    first = g_first_art;
    std::fseek(kfp, 0L, 0); // rewind file
    for (std::string kill_line = get_a_line(kfp); !kill_line.empty(); kill_line = get_a_line(kfp))
    {
        if (kill_line.back() == '\n')
        {
            kill_line.pop_back();
        }
        const std::string_view line = skip_leading_space(kill_line);
        if (line.size() >= 4 && line.substr(0, 4) == "THRU")
        {
            const std::string      rc_name = g_newsgroup_ptr->m_rc->name.generic_string();
            const std::size_t      len = rc_name.size();
            const std::string_view thru_args = skip_leading_space(line.substr(4));
            if (thru_args.size() <= len || thru_args.substr(0, len) != rc_name ||
                !std::isspace(static_cast<unsigned char>(thru_args[len])))
            {
                continue;
            }
            const std::string_view article_text = skip_leading_space(thru_args.substr(len));
            long                   article_num{};
            (void) std::from_chars(article_text.data(), article_text.data() + article_text.size(), article_num);
            first = ArticleNum{article_num + 1};
            first = std::max(first, g_first_art);
            if (first > g_last_art)
            {
                first = article_after(g_last_art);
            }
            continue;
        }
        if (!line.empty() && line.front() == 'I')
        {
            const std::string_view include_text = skip_leading_space(skip_non_space_prefix(line.substr(1)));
            if (include_text.empty())
            {
                continue;
            }
            std::string include_name = file_exp(include_text);
            if (include_name.empty())
            {
                continue;
            }
            if (include_name.find('/') == std::string::npos)
            {
                set_newsgroup_name(include_name);
                include_name = file_exp(get_env_var("KILLLOCAL", s_kill_local));
                set_newsgroup_name(g_newsgroup_ptr->rc_line());
            }
            std::FILE *incfile = std::fopen(include_name.c_str(), "r");
            if (incfile != nullptr)
            {
                int ret = do_file(incfile, entering);
                std::fclose(incfile);
                if (ret)
                {
                    return ret;
                }
            }
            continue;
        }
        std::string_view command_view = line;
        if (!command_view.empty() && command_view.front() == 'X') // exit command?
        {
            if (entering)
            {
                exit_cmds = true;
                continue;
            }
            command_view.remove_prefix(1);
        }
        else if (!entering)
        {
            continue;
        }
        std::string command{command_view};

        if (!command.empty() && command.front() == '&')
        {
            mention(command);
            switcheroo(command);
        }
        else if (!command.empty() && command.front() == '/')
        {
            g_kill_store.state |= KFS_NORMAL_LINES;
            if (g_first_art > g_last_art)
            {
                continue;
            }
            if (last_kill_type)
            {
                if (g_status.end(g_newsgroup_ptr->m_to_read, "article"))
                {
                    mentioned = true;
                    carriage_return();
                    fmt::print("{}", g_msg);
                    newline();
                }
            }
            g_status.init(g_newsgroup_ptr->m_to_read);
            last_kill_type = '/';
            mention(command);
            mentioned = true;
            switch (art_search(command, false))
            {
            case SRCH_ABORT:
                continue;

            case SRCH_INTR:
                if (g_verbose)
                {
                    fmt::print("\n(Interrupted at article {})\n", g_nav.target.num.value_of());
                }
                else
                {
                    fmt::print("\n(Intr at {})\n", g_nav.target.num.value_of());
                }
                term_down(2);
                return -1;

            case SRCH_DONE:
                break;

            case SRCH_SUBJ_DONE:
                // std::fputs("\tsubject not found (?)\n",stdout);
                break;

            case SRCH_NOT_FOUND:
                // std::fputs("\tnot found\n",stdout);
                break;

            case SRCH_FOUND:
                // std::fputs("\tfound\n",stdout);
                break;

            case SRCH_ERROR:
                break;
            }
        }
        else if (first_time && !command.empty() && command.front() == '<')
        {
            if (last_kill_type != '<')
            {
                if (last_kill_type)
                {
                    if (g_status.end(g_newsgroup_ptr->m_to_read, "article"))
                    {
                        mentioned = true;
                        carriage_return();
                        fmt::print("{}", g_msg);
                        newline();
                    }
                }
                g_status.init(g_newsgroup_ptr->m_to_read);
                last_kill_type = '<';
            }
            const std::string_view command_text{command};
            std::string_view       msg_id{command_text};
            std::string_view       cmd{"T,"};
            const std::size_t      split = command_text.find(' ');
            if (split != std::string_view::npos)
            {
                msg_id = command_text.substr(0, split);
                cmd = command_text.substr(split + 1);
            }
            Article *ap = get_article(msg_id);
            if (ap != nullptr)
            {
                if ((ap->m_flags & AF_FAKE) && !ap->m_child1)
                {
                    std::string_view thread_cmd = cmd;
                    if (!thread_cmd.empty() && thread_cmd.front() == 'T')
                    {
                        thread_cmd.remove_prefix(1);
                    }
                    const std::size_t thread_cmd_index =
                        thread_cmd.empty() ? std::string_view::npos : s_thread_cmd_ltr.find(thread_cmd.front());
                    if (thread_cmd_index != std::string_view::npos)
                    {
                        ap->m_auto_flags = s_thread_cmd_flag[thread_cmd_index];
                        if (ap->m_auto_flags & AUTO_KILL_MASK)
                        {
                            thread_kill_cnt++;
                        }
                        else
                        {
                            thread_select_cnt++;
                        }
                    }
                }
                else
                {
                    g_nav.target = {ap->article_num(), ap};
                    perform(cmd, false);
                    if (ap->m_auto_flags & AUTO_SEL_MASK)
                    {
                        thread_select_cnt++;
                    }
                    else if (ap->m_auto_flags & AUTO_KILL_MASK)
                    {
                        thread_kill_cnt++;
                    }
                }
            }
            g_nav.target.num = article_after(g_last_art);
            g_kill_store.state |= KFS_THREAD_LINES;
        }
        else if (!command.empty() && command.front() == '<')
        {
            g_kill_store.state |= KFS_THREAD_LINES;
        }
        else if (!command.empty() && command.front() == '*')
        {
            int killmask = AF_UNREAD;
            switch (command.size() > 1 ? command[1] : '\0')
            {
            case 'X':
                killmask |= g_sel.mask; // don't kill selected articles
                // FALL THROUGH

            case 'j':
                g_cache.walk(kill_file_junk, killmask);
                break;
            }
            g_kill_store.state |= KFS_NORMAL_LINES;
        }
    }
    if (thread_kill_cnt)
    {
        mention(fmt::format("{} auto-kill command{}.", thread_kill_cnt, plural(thread_kill_cnt)));
        mentioned = true;
    }
    if (thread_select_cnt)
    {
        mention(fmt::format("{} auto-select command{}.", thread_select_cnt, plural(thread_select_cnt)));
        mentioned = true;
    }
    if (last_kill_type)
    {
        if (g_status.end(g_newsgroup_ptr->m_to_read, "article"))
        {
            mentioned = true;
            carriage_return();
            fmt::print("{}", g_msg);
            newline();
        }
    }
    return 0;
}

void KillFileProcessor::kill_unwanted(ArticleNum starting, std::string_view message, int entering)
{
    bool      intr = false; // did we get an interrupt?
    MinorMode oldmode = g_mode;
    bool      anytokill = (g_newsgroup_ptr->m_to_read > 0);

    set_mode(GM_READ, MM_PROCESSING_KILL);
    if ((entering || exit_cmds) && (local_kfp || global_kfp))
    {
        exit_cmds = false;
        ArticleNum oldfirst = g_first_art;
        g_first_art = starting;
        clear();
        if (!message.empty() && (g_verbose || entering))
        {
            fmt::print("{}", message);
        }

        mentioned = false;
        if (local_kfp)
        {
            if (entering)
            {
                g_kill_store.state |= KFS_LOCAL_CHANGES;
            }
            intr = do_file(local_kfp, entering);
        }
        open(KF_GLOBAL); // Just in case the name changed
        if (global_kfp && !intr)
        {
            intr = do_file(global_kfp, entering);
        }
        newline();
        if (entering && mentioned && g_novice_delays)
        {
            if (g_verbose)
            {
                get_anything();
            }
            else
            {
                pad(g_just_a_sec);
            }
        }
        if (anytokill) // if there was anything to kill
        {
            g_force_last = false; // allow for having killed it all
        }
        g_first_art = oldfirst;
    }
    if (!entering && (g_kill_store.state & KFS_LOCAL_CHANGES) && !intr)
    {
        g_kill_store.rewrite_kill_file(g_last_art);
    }
    set_mode(g_general_mode, oldmode);
}

void KillFileProcessor::open(int local)
{
    const fs::path kname{
        file_exp(local ? get_env_var("KILLLOCAL", s_kill_local) : get_env_var("KILLGLOBAL", s_kill_global))};

    // delete the file if it is empty
    if (fs::exists(kname) && fs::file_size(kname) == 0)
    {
        fs::remove(kname);
    }
    close(local);
    if (local)
    {
        local_kfp = std::fopen(kname.string().c_str(), "r");
    }
    else
    {
        global_kfp = std::fopen(kname.string().c_str(), "r");
    }
}

void KillFileProcessor::close(int local)
{
    std::FILE *&reader = local ? local_kfp : global_kfp;
    if (reader)
    {
        std::fclose(reader);
        reader = nullptr;
    }
}
