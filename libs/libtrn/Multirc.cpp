/* Multirc.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/Multirc.h>

#include <internal/rcstuff-internal.h>

#include <config/common.h>
#include <config/file_access.h>
#include <config/process.h>
#include <config/terminal_mode.h>
#include <nntp/nntpclient.h>
#include <trn/datasrc.h>
#include <trn/final.h>
#include <trn/init.h>
#include <trn/last.h>
#include <trn/ngdata.h>
#include <trn/rcstuff.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>

#include <fmt/format.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <string>
#include <thread>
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

    const std::string lock_path = rp->lock_name.string();
    std::string       runninghost;
    for (;;)
    {
        std::FILE *fp = std::fopen(lock_path.c_str(), "r");
        if (fp == nullptr)
        {
            const int       open_error = errno;
            std::error_code error;
            if (open_error != ENOENT || fs::is_symlink(fs::symlink_status(rp->lock_name, error)))
            {
                fmt::print("Can't read {}\n", rp->lock_name.generic_string());
                rp->lock_name.clear();
                return false;
            }

            const std::string        contents = fmt::format("{}\n{}\n", g_our_pid, g_local_host);
            const WriteNewFileResult result = write_new_file(lock_path.c_str(), contents);
            if (result == WriteNewFileResult::EXISTS)
            {
                continue;
            }
            if (result == WriteNewFileResult::WRITTEN)
            {
                return true;
            }
            if (result == WriteNewFileResult::WRITE_FAILED)
            {
                fs::remove(rp->lock_name, error);
            }
            fmt::print("Can't create {}\n", rp->lock_name.generic_string());
            rp->lock_name.clear();
            sig_catcher(0);
            return false;
        }

        const std::string pid_line = get_a_line(fp);
        const char *const pid_end = pid_line.data() + pid_line.size();
        const char *const pid_begin =
            std::find_if_not(pid_line.data(), pid_end, [](unsigned char ch) { return std::isspace(ch); });
        const std::from_chars_result pid = std::from_chars(pid_begin, pid_end, processnum);
        runninghost = get_a_line(fp);
        const bool valid_pid = !std::ferror(fp) && pid.ec == std::errc{} && processnum > 0 &&
                               std::all_of(pid.ptr, pid_end, [](unsigned char ch) { return std::isspace(ch); });
        std::fclose(fp);
        if (!valid_pid)
        {
            fmt::print("Can't read a valid process ID from {}\n", rp->lock_name.generic_string());
            rp->lock_name.clear();
            return false;
        }
        if (!runninghost.empty() && runninghost.back() == '\n')
        {
            runninghost.pop_back();
        }
        break;
    }
    if (processnum)
    {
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
            rp->lock_name.clear();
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
        const ProcessState state = get_process_state(processnum);
        if (state == ProcessState::NOT_RUNNING)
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
                fmt::print("\n{}  To override this, remove the lock file: {}\n",
                           state == ProcessState::RUNNING ? "It looks like that process still exists."
                                                          : "Couldn't confirm that the lock owner has exited.",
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
            rp->lock_name.clear();
            finalize(0);
        }
    }
    std::FILE *fp = std::fopen(lock_path.c_str(), "w");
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
        NewsrcOpenResult result = NewsrcOpenResult::FAILED;
        if (!(rp->data_source->m_flags & DF_UNAVAILABLE) && lock_newsrc(rp) && rp->data_source->open())
        {
            result = open_newsrc(rp);
        }
        if (result == NewsrcOpenResult::OPENED)
        {
            rp->data_source->m_flags |= DF_ACTIVE;
            rp->flags |= RF_ACTIVE;
            had_success = true;
            continue;
        }
        unlock_newsrc(rp);
        if (result == NewsrcOpenResult::BACKUP_FAILED)
        {
            for (Newsrc *opened = m_first; opened != rp; opened = opened->next)
            {
                if (opened->flags & RF_ACTIVE)
                {
                    unlock_newsrc(opened);
                }
            }
            finalize(1);
        }
        had_trouble = true;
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
