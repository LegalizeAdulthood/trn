/* kfile.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/kfile.h>

#include "kfile-private.h"

#include <config/common.h>
#include <config/env.h>
#include <trn/artsrch.h>
#include <trn/bits.h>
#include <trn/cache.h>
#include <trn/color.h>
#include <trn/hash.h>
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

#include <fmt/format.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

KillFileProcessor g_kill{};

KillFilePersistence g_kill_store{};


AutoKillFlags s_thread_cmd_flag[]{
    AUTO_KILL_THD, AUTO_KILL_SBJ, AUTO_KILL_FOL, AUTO_KILL_1, AUTO_SEL_THD, AUTO_SEL_SBJ, AUTO_SEL_FOL, AUTO_SEL_1,
};

bool is_space(char ch)
{
    return std::isspace(static_cast<unsigned char>(ch));
}

std::string_view skip_leading_space(std::string_view text)
{
    const std::string_view::const_iterator first = std::find_if_not(text.begin(), text.end(), is_space);
    text.remove_prefix(static_cast<std::size_t>(first - text.begin()));
    return text;
}

// edit KILL file for newsgroup

void edit_kill_file()
{
    fs::path kill_file;

    if (g_in_ng)
    {
        if (g_kill_store.state & KFS_LOCAL_CHANGES)
        {
            g_kill_store.rewrite_kill_file(g_last_art);
        }
        if (!(g_kill_store.state & KFS_GLOBAL_THREAD_FILE))
        {
            for (Subject *sp = g_subj.first; sp; sp = sp->m_next)
            {
                sp->clear_subject();
            }
        }
        kill_file = file_exp(get_env_var("KILLLOCAL", s_kill_local));
    }
    else
    {
        kill_file = file_exp(get_env_var("KILLGLOBAL", s_kill_global));
    }
    std::error_code error;
    fs::create_directories(kill_file.parent_path(), error);
    if (!error)
    {
        const std::string command = editor_command(kill_file.string());
        fmt::print("\nEditing {} KILL file:\n{}\n", g_in_ng ? "local" : "global", command);
        term_down(3);
        reset_tty();                      // make sure tty is friendly
        do_shell(SH, command);            // invoke the shell
        no_echo();                       // and make terminal
        cr_mode();                       // unfriendly again
        g_kill.open(g_in_ng);
        if (g_kill.local_kfp)
        {
            std::fseek(g_kill.local_kfp, 0L, 0); // rewind file
            g_kill_store.state &= ~KFS_NORMAL_LINES;
            for (std::string kill_line = get_a_line(g_kill.local_kfp); !kill_line.empty();
                 kill_line = get_a_line(g_kill.local_kfp))
            {
                const std::string_view line = skip_leading_space(kill_line);
                if (!line.empty() && (line.front() == '/' || line.front() == '*'))
                {
                    g_kill_store.state |= KFS_NORMAL_LINES;
                }
                else if (!line.empty() && line.front() == '<')
                {
                    std::string_view  msg_id{line};
                    std::string_view  cmd{","};
                    const std::size_t split = line.find(' ');
                    if (split != std::string_view::npos)
                    {
                        msg_id = line.substr(0, split);
                        cmd = line.substr(split + 1);
                    }
                    Article *ap = get_article(msg_id);
                    if (ap != nullptr)
                    {
                        std::string_view thread_cmd = cmd;
                        if (!thread_cmd.empty() && thread_cmd.front() == 'T')
                        {
                            thread_cmd.remove_prefix(1);
                        }
                        const std::size_t thread_cmd_index =
                            thread_cmd.empty() ? std::string_view::npos
                                               : s_thread_cmd_ltr.find(thread_cmd.front());
                        if (thread_cmd_index != std::string_view::npos)
                        {
                            ap->m_auto_flags |= s_thread_cmd_flag[thread_cmd_index];
                        }
                    }
                }
            }
        }
    }
    else
    {
        fmt::print("Can't make {}\n", kill_file.string());
        term_down(1);
    }
}
