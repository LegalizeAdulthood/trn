/* KillFilePersistence.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/KillFilePersistence.h>

#include "kfile-private.h"

#include "kfile-private.h"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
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
#include <thread>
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

static constexpr std::string_view s_kill_threads{KILL_THREADS};

inline long kill_file_day_num(long x)
{
    return (long) std::time(nullptr) / 86400 - 10490 - x;
}

static int write_local_thread_commands(int keylen, HashDatum *data, int extra)
{
    return g_kill_store.write_local_thread_commands(keylen, data, extra);
}

static int write_global_thread_commands(int keylen, HashDatum *data, int appending)
{
    return g_kill_store.write_global_thread_commands(keylen, data, appending);
}

static int age_thread_commands(int keylen, HashDatum *data, int elapsed_days)
{
    return g_kill_store.age_thread_commands(keylen, data, elapsed_days);
}

void KillFilePersistence::init()
{
    std::string kill_threads = get_env_var("KILLTHREADS", s_kill_threads);
    if (!kill_threads.empty() && kill_threads != "none")
    {
        day_num = kill_file_day_num(0);
        thread_cnt = 0;
        change_thread_cnt = 0;
        std::FILE *fp = std::fopen(file_exp(kill_threads).c_str(), "r");
        if (fp != nullptr)
        {
            g_msg_id_hash = new HashTable(1999, msg_id_cmp);
            for (std::string thread_line = get_a_line(fp); !thread_line.empty(); thread_line = get_a_line(fp))
            {
                const std::string_view line{thread_line};
                if (line.front() == '<')
                {
                    std::string_view  message_id = line;
                    std::string_view  command{","};
                    const std::size_t split = line.find(' ');
                    if (split != std::string_view::npos)
                    {
                        message_id = line.substr(0, split);
                        command = line.substr(split + 1);
                    }
                    const char       command_char = command.empty() ? '\0' : command.front();
                    std::string_view age_text = command.empty() ? std::string_view{} : command.substr(1);
                    age_text = skip_leading_space(age_text);
                    long command_day{};
                    (void) std::from_chars(age_text.data(), age_text.data() + age_text.size(), command_day);
                    const int age = static_cast<int>(day_num - command_day);
                    if (age > KF_MAX_DAYS)
                    {
                        change_thread_cnt++;
                        continue;
                    }
                    const std::size_t thread_cmd = s_thread_cmd_ltr.find(command_char);
                    if (thread_cmd != std::string_view::npos)
                    {
                        int       auto_flag = s_thread_cmd_flag[thread_cmd];
                        HashDatum data = g_hash_cursor.fetch(g_msg_id_hash, message_id);
                        if (!data.dat_ptr)
                        {
                            data = make_pending_msg_id(message_id, auto_flag | age);
                        }
                        else
                        {
                            change_thread_cnt++;
                            data.dat_len = auto_flag | age;
                        }
                        g_hash_cursor.store_last(data);
                    }
                    thread_cnt++;
                }
            }
            std::fclose(fp);
        }
        state |= KFS_GLOBAL_THREAD_FILE;
        local_change_clear = KFS_LOCAL_CHANGES;
        thread_change_set = KFS_THREAD_CHANGES;
    }
    else
    {
        local_change_clear = KFS_LOCAL_CHANGES | KFS_THREAD_CHANGES;
        thread_change_set = KFS_LOCAL_CHANGES | KFS_THREAD_CHANGES;
    }
}

int KillFilePersistence::write_local_thread_commands(int keylen, HashDatum *data, int extra)
{
    Article *ap = (Article *) data->dat_ptr;
    int      autofl = ap->m_auto_flags;
    char     ch;

    if (autofl && ((ap->m_flags & AF_EXISTS) || ap->m_child1))
    {
        // The arrays are in priority order, so find highest priority bit.
        for (std::size_t i = 0; i < s_thread_cmd_ltr.size(); i++)
        {
            if (autofl & s_thread_cmd_flag[i])
            {
                ch = s_thread_cmd_ltr[i];
                break;
            }
        }
        fmt::print(new_fp, "{} T{}\n", ap->msg_id_view(), ch);
    }
    return 0;
}

void KillFilePersistence::rewrite_kill_file(ArticleNum thru)
{
    bool                     has_content = (state & (KFS_THREAD_LINES | KFS_GLOBAL_THREAD_FILE)) == KFS_THREAD_LINES;
    bool                     has_star_commands = false;
    bool                     needs_newline = false;
    const fs::path           killname{file_exp(get_env_var("KILLLOCAL", s_kill_local))};
    std::error_code          error;
    std::vector<std::string> kill_lines;

    if (g_kill.local_kfp)
    {
        std::fseek(g_kill.local_kfp, 0L, 0); // rewind current file
        for (std::string line = get_a_line(g_kill.local_kfp); !line.empty(); line = get_a_line(g_kill.local_kfp))
        {
            kill_lines.push_back(line);
        }
        // Close the reader before removing its file on Windows.
        g_kill.close(KF_LOCAL);
    }
    else
    {
        fs::create_directories(killname.parent_path(), error);
    }
    fs::remove(killname, error); // to prevent file reuse
    state &= ~(local_change_clear | KFS_NORMAL_LINES);
    new_fp = std::fopen(killname.string().c_str(), "w");
    if (new_fp != nullptr)
    {
        fmt::print(new_fp, "THRU {} {}\n", g_newsgroup_ptr->m_rc->name.generic_string(), thru.value_of());
        for (const std::string &kill_line : kill_lines)
        {
            const std::string_view line{kill_line};
            if (line.substr(0, 4) == "THRU")
            {
                const std::string      rc_name = g_newsgroup_ptr->m_rc->name.generic_string();
                const std::size_t      len = rc_name.size();
                const std::string_view thru_args = skip_leading_space(line.substr(4));
                if (!thru_args.empty() && std::isdigit(static_cast<unsigned char>(thru_args.front())))
                {
                    continue;
                }
                if (thru_args.size() < len || thru_args.substr(0, len) != rc_name ||
                    (thru_args.size() > len && !std::isspace(static_cast<unsigned char>(thru_args[len]))))
                {
                    fmt::print(new_fp, "{}", kill_line);
                    needs_newline = kill_line.back() != '\n';
                }
                continue;
            }
            const std::string_view line_text = skip_leading_space(kill_line);
            // Leave out any outdated thread commands
            if (!line_text.empty() && (line_text.front() == 'T' || line_text.front() == '<'))
            {
                continue;
            }
            // Write star commands after other kill commands
            if (!line_text.empty() && line_text.front() == '*')
            {
                has_star_commands = true;
            }
            else
            {
                fmt::print(new_fp, "{}", kill_line);
                needs_newline = kill_line.back() != '\n';
            }
            has_content = true;
        }
        if (needs_newline)
        {
            std::putc('\n', new_fp);
        }
        if (has_star_commands)
        {
            for (const std::string &kill_line : kill_lines)
            {
                const std::string_view line_text = skip_leading_space(kill_line);
                if (!line_text.empty() && line_text.front() == '*')
                {
                    fmt::print(new_fp, "{}", kill_line);
                    needs_newline = kill_line.back() != '\n';
                }
            }
            if (needs_newline)
            {
                std::putc('\n', new_fp);
            }
        }
        if (!(state & KFS_GLOBAL_THREAD_FILE))
        {
            // Append all the still-valid thread commands
            g_hash_cursor.walk(g_msg_id_hash, &::write_local_thread_commands, 0);
        }
        std::fclose(new_fp);
        if (!has_content)
        {
            fs::remove(killname, error);
        }
        g_kill.open(KF_LOCAL); // and reopen local file
    }
    else
    {
        fmt::print("Can't create {}\n", killname.string());
    }
}

int KillFilePersistence::write_global_thread_commands(int keylen, HashDatum *data, int appending)
{
    int              autofl;
    int              age;
    std::string_view msgid;
    char             ch;

    if (data->dat_len)
    {
        if (appending)
        {
            return 0;
        }
        autofl = data->dat_len;
        age = autofl & KF_AGE_MASK;
        msgid = hash_msg_id_view(*data);
    }
    else
    {
        Article *ap = (Article *) data->dat_ptr;
        autofl = ap->m_auto_flags;
        if (!autofl || (appending && (autofl & AUTO_OLD)))
        {
            return 0;
        }
        ap->m_auto_flags |= AUTO_OLD;
        age = 0;
        msgid = ap->msg_id_view();
    }

    // The arrays are in priority order, so find highest priority bit.
    for (std::size_t i = 0; i < s_thread_cmd_ltr.size(); i++)
    {
        if (autofl & s_thread_cmd_flag[i])
        {
            ch = s_thread_cmd_ltr[i];
            break;
        }
    }
    fmt::print(new_fp, "{} {} {}\n", msgid, ch, day_num - age);
    thread_cnt++;

    return 0;
}

int KillFilePersistence::age_thread_commands(int keylen, HashDatum *data, int elapsed_days)
{
    if (data->dat_len)
    {
        int age = (data->dat_len & KF_AGE_MASK) + elapsed_days;
        if (age > KF_MAX_DAYS)
        {
            free_pending_msg_id(data);
            change_thread_cnt++;
            return -1;
        }
        data->dat_len += elapsed_days;
    }
    else
    {
        Article *ap = (Article *) data->dat_ptr;
        if (ap->m_auto_flags & AUTO_OLD)
        {
            ap->m_auto_flags &= ~AUTO_OLD;
            change_thread_cnt++;
            state |= KFS_THREAD_CHANGES;
        }
    }
    return 0;
}

void KillFilePersistence::update_thread_kill_file()
{
    if (!(state & KFS_GLOBAL_THREAD_FILE))
    {
        return;
    }

    int elapsed_days = kill_file_day_num(day_num);
    if (elapsed_days)
    {
        g_hash_cursor.walk(g_msg_id_hash, &::age_thread_commands, elapsed_days);
        day_num += elapsed_days;
    }

    if (!(state & KFS_THREAD_CHANGES))
    {
        return;
    }

    const fs::path  kname{file_exp(get_env_var("KILLTHREADS", s_kill_threads))};
    std::error_code error;
    fs::create_directories(kname.parent_path(), error);
    if (change_thread_cnt * 5 > thread_cnt)
    {
        fs::remove(kname, error); // to prevent file reuse
        new_fp = std::fopen(kname.string().c_str(), "w");
        if (new_fp == nullptr)
        {
            return; // Yikes!
        }
        thread_cnt = 0;
        change_thread_cnt = 0;
        g_hash_cursor.walk(g_msg_id_hash, &::write_global_thread_commands, 0); // Rewrite
    }
    else
    {
        new_fp = std::fopen(kname.string().c_str(), "a");
        if (new_fp == nullptr)
        {
            return; // Yikes!
        }
        g_hash_cursor.walk(g_msg_id_hash, &::write_global_thread_commands, 1); // Append
    }
    std::fclose(new_fp);

    state &= ~KFS_THREAD_CHANGES;
}

void KillFilePersistence::append(std::string_view cmd, bool local)
{
    const fs::path kill_file{
        file_exp(local ? get_env_var("KILLLOCAL", s_kill_local) : get_env_var("KILLGLOBAL", s_kill_global))};
    if (!make_dir(kill_file, MD_FILE))
    {
        if (g_verbose)
        {
            fmt::print("\nDepositing command in {}...", kill_file.string());
        }
        else
        {
            fmt::print("\n--> {}...", kill_file.string());
        }
        std::fflush(stdout);
        if (g_novice_delays)
        {
            std::this_thread::sleep_for(std::chrono::seconds{2});
        }
        std::error_code      error;
        const std::uintmax_t file_size = fs::file_size(kill_file, error);
        bool                 needs_newline = !error && file_size > 0;
        if (needs_newline)
        {
            std::ifstream input{kill_file, std::ios::binary};
            input.seekg(-1, std::ios::end);
            char last_char{};
            input.get(last_char);
            needs_newline = input && last_char != '\n';
        }

        std::ofstream output{kill_file, std::ios::app};
        if (output)
        {
            if (needs_newline)
            {
                output.put('\n');
            }
            output << cmd << '\n';
            output.close();
            if (local && !g_kill.local_kfp)
            {
                g_kill.open(KF_LOCAL);
            }
            fmt::print("done\n");
        }
        else
        {
            fmt::print("Can't open {}\n", kill_file.string());
        }
        term_down(2);
    }
    state |= KFS_NORMAL_LINES;
}
