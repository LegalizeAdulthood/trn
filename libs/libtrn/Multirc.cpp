/* Multirc.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/Multirc.h>

#include "rcstuff-internal.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <chrono>
#include <config/common.h>
#include <config/env.h>
#include <config/process.h>
#include <config/string_case_compare.h>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fmt/format.h>
#include <iterator>
#include <nntp/nntpclient.h>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <trn/autosub.h>
#include <trn/bits.h>
#include <trn/cache.h>
#include <trn/datasrc.h>
#include <trn/final.h>
#include <trn/hash.h>
#include <trn/IniDocument.h>
#include <trn/IniSectionValues.h>
#include <trn/init.h>
#include <trn/last.h>
#include <trn/NewsrcCheckpoint.h>
#include <trn/ngdata.h>
#include <trn/nntp.h>
#include <trn/only.h>
#include <trn/RcGroupConfig.h>
#include <trn/rcln.h>
#include <trn/rcstuff.h>
#include <trn/rt-page.h>
#include <trn/rt-select.h>
#include <trn/size_cast.h>
#include <trn/smisc.h>
#include <trn/string-algos.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/univ.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>
#include <vector>

namespace fs = std::filesystem;

static std::size_t count_newsrc_lines(const fs::path &path)
{
    std::FILE *fp = std::fopen(path.string().c_str(), "r");
    if (fp == nullptr)
    {
        return 200;
    }

    std::size_t count = 0;
    int         ch;
    bool        saw_any = false;
    bool        last_was_newline = true;
    while ((ch = std::fgetc(fp)) != EOF)
    {
        saw_any = true;
        last_was_newline = ch == '\n';
        if (last_was_newline)
        {
            ++count;
        }
    }
    if (saw_any && !last_was_newline)
    {
        ++count;
    }
    std::fclose(fp);
    return count;
}

static void reserve_newsgroup_data(Multirc *mptr)
{
    if (!g_newsgroup_data.empty())
    {
        return;
    }

    std::size_t count = NEWSGROUP_DATA_RESERVE_SLACK;
    for (Newsrc *rp = mptr->m_first; rp; rp = rp->next)
    {
        count += count_newsrc_lines(rp->name);
    }
    ensure_newsgroup_data_capacity(count);
}

static bool lock_newsrc(Newsrc *rp)
{
    long processnum = 0;

    if (g_check_flag)
    {
        return true;
    }

    const std::string rcname = file_exp(NEWSRC_FILE);
    if (rp->name == rcname)
    {
        rp->lock_name = file_exp(NEWSRC_LOCK_FILE);
    }
    else
    {
        rp->info_name = rp->name;
        rp->info_name += ".info";
        rp->lock_name = rp->name;
        rp->lock_name += ".LOCK";
    }

    std::string runninghost;
    if (std::FILE *fp = std::fopen(rp->lock_name.string().c_str(), "r"))
    {
        const std::string pid_line = get_a_line(fp);
        if (!pid_line.empty())
        {
            std::string_view                       pid_text{pid_line};
            const std::string_view::const_iterator pid_text_start = std::find_if_not(
                pid_text.begin(), pid_text.end(), [](char ch) { return std::isspace(static_cast<unsigned char>(ch)); });
            pid_text.remove_prefix(static_cast<std::size_t>(pid_text_start - pid_text.begin()));
            (void) std::from_chars(pid_text.data(), pid_text.data() + pid_text.size(), processnum);
            runninghost = get_a_line(fp);
            if (!runninghost.empty() && runninghost.back() == '\n')
            {
                runninghost.pop_back();
            }
        }
        std::fclose(fp);
    }
    if (processnum)
    {
#ifdef CHECK_NEWSRC_LOCK_PROCESS
        if (g_verbose)
        {
            fmt::print("\nThe requested newsrc is locked by process {} on host {}.\n", processnum, runninghost);
        }
        else
        {
            fmt::print("\nNewsrc locked by {} on host {}.\n", processnum, runninghost);
        }
        term_down(2);
        if (g_local_host != runninghost)
        {
            if (g_verbose)
            {
                fmt::print("\n"
                           "Since that's not the same host as this one ({}), we must\n"
                           "assume that process still exists.  To override this check, remove\n"
                           "the lock file: {}\n",
                           g_local_host, rp->lock_name.generic_string());
            }
            else
            {
                fmt::print("\nThis host ({}) doesn't match.\nCan't unlock {}.\n", g_local_host,
                           rp->lock_name.generic_string());
            }
            term_down(2);
            if (g_bizarre)
            {
                reset_tty();
            }
            finalize(0);
        }
        if (processnum == g_our_pid)
        {
            if (g_verbose)
            {
                fmt::print("\n"
                           "Hey, that *my* pid!  Your access file is trying to use the same newsrc\n"
                           "more than once.\n");
            }
            else
            {
                fmt::print("\nAccess file error (our pid detected).\n");
            }
            term_down(2);
            return false;
        }
        if (!can_signal_process(processnum))
        {
            // Process is apparently gone
            std::this_thread::sleep_for(std::chrono::seconds{2});
            if (g_verbose)
            {
                fmt::print("\n"
                           "That process does not seem to exist anymore.  The count of read articles\n"
                           "may be incorrect in the last newsgroup accessed by that other (defunct)\n"
                           "process.\n\n");
            }
            else
            {
                fmt::print("\nProcess crashed.\n");
            }
            if (!g_last_run.newsgroup_name.empty())
            {
                if (g_verbose)
                {
                    fmt::print("(The last newsgroup accessed was {}.)\n\n", g_last_run.newsgroup_name);
                }
                else
                {
                    fmt::print("(In {}.)\n\n", g_last_run.newsgroup_name);
                }
            }
            term_down(2);
            get_anything();
            newline();
        }
        else
        {
            if (g_verbose)
            {
                fmt::print("\n"
                           "It looks like that process still exists.  To override this, remove\n"
                           "the lock file: {}\n",
                           rp->lock_name.generic_string());
            }
            else
            {
                fmt::print("\nCan't unlock {}.\n", rp->lock_name.generic_string());
            }
            term_down(2);
            if (g_bizarre)
            {
                reset_tty();
            }
            finalize(0);
        }
#endif
    }
    std::FILE *fp = std::fopen(rp->lock_name.string().c_str(), "w");
    if (fp == nullptr)
    {
        fmt::print("Can't create {}\n", rp->lock_name.generic_string());
        sig_catcher(0);
    }
    fmt::print(fp, "{}\n{}\n", g_our_pid, g_local_host);
    std::fclose(fp);
    return true;
}

bool Multirc::use_multirc()
{
    bool had_trouble = false;
    bool had_success = false;

    reserve_newsgroup_data(this);
    for (Newsrc *rp = m_first; rp; rp = rp->next)
    {
        if ((rp->data_source->m_flags & DF_UNAVAILABLE) || !lock_newsrc(rp) //
            || !rp->data_source->open() || !open_newsrc(rp))
        {
            unlock_newsrc(rp);
            had_trouble = true;
        }
        else
        {
            rp->data_source->m_flags |= DF_ACTIVE;
            rp->flags |= RF_ACTIVE;
            had_success = true;
        }
    }
    if (had_trouble)
    {
        get_anything();
    }
    if (!had_success)
    {
        return false;
    }
    g_multirc = this;
    if (!write_newsrcs(g_multirc))
    {
        get_anything();
    }
    return true;
}

bool Multirc::use_next_multirc()
{
    Multirc *mp = multirc_ptr(m_num);

    unuse_multirc(this);

    while (true)
    {
        mp = multirc_next(mp);
        if (!mp)
        {
            mp = multirc_low();
        }
        if (mp == this)
        {
            use_multirc();
            return false;
        }
        if (mp->use_multirc())
        {
            break;
        }
    }
    return true;
}

bool Multirc::use_prev_multirc()
{
    Multirc *mp = multirc_ptr(m_num);

    unuse_multirc(this);

    while (true)
    {
        mp = multirc_prev(mp);
        if (!mp)
        {
            mp = multirc_high();
        }
        if (mp == this)
        {
            use_multirc();
            return false;
        }
        if (mp->use_multirc())
        {
            break;
        }
    }
    return true;
}

std::string Multirc::multirc_name() const
{
    if (m_first->next)
    {
        return "<each-newsrc>";
    }
    return m_first->name.filename().generic_string();
}
