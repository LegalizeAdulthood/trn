/* trn/KillFileProcessor.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_KILL_FILE_PROCESSOR_H
#define TRN_KILL_FILE_PROCESSOR_H

#include <config/typedef.h>

#include <cstdio>
#include <string_view>

struct KillFileProcessor
{
    void open(int local);
    void close(int local);
    void kill_unwanted(ArticleNum starting, std::string_view message, int entering);

    // TODO: private
    int do_file(std::FILE *kfp, int entering);

    std::FILE *local_kfp{};  // local (for this newsgroup) file
    std::FILE *global_kfp{}; // global article killer file
    ArticleNum first{};      // used as g_first_art when killing
    bool       exit_cmds{};
    bool       mentioned{};
};

#endif
