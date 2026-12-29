/* trn/KillFilePersistence.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_KILL_FILE_PERSISTENCE_H
#define TRN_KILL_FILE_PERSISTENCE_H

#include <config/typedef.h>
#include <trn/enum-flags.h>

#include <cstdint>
#include <cstdio>
#include <string_view>

struct HashDatum;

enum KillFileStateFlags : std::uint16_t
{
    KFS_NONE = 0x0000,
    KFS_LOCAL_CHANGES = 0x0001,
    KFS_THREAD_CHANGES = 0x0002,
    KFS_NORMAL_LINES = 0x0010,
    KFS_THREAD_LINES = 0x0020,
    KFS_GLOBAL_THREAD_FILE = 0x1000
};
DECLARE_FLAGS_ENUM(KillFileStateFlags, std::uint16_t);

struct KillFilePersistence
{
    void init();
    void rewrite_kill_file(ArticleNum thru);
    void update_thread_kill_file();
    void append(std::string_view cmd, bool local);

    // TODO: private
    int write_local_thread_commands(int keylen, HashDatum *data, int extra);
    int age_thread_commands(int keylen, HashDatum *data, int elapsed_days);
    int write_global_thread_commands(int keylen, HashDatum *data, int appending);

    KillFileStateFlags state{};              // the state of our kill files
    KillFileStateFlags thread_change_set{};  // bits to set for thread changes
    KillFileStateFlags local_change_clear{}; // bits to clear local changes
    int                change_thread_cnt{};  // # entries changed from old to new
    int                thread_cnt{};         // # entries in the thread kfile
    long               day_num{};            // day number for thread killfile
    std::FILE         *new_fp{};
};

#endif
