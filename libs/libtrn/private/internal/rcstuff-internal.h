/* rcstuff-internal.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_RCSTUFF_INTERNAL_H
#define TRN_RCSTUFF_INTERNAL_H

#include <trn/terminal.h>

#include <cstddef>
#include <string>
#include <string_view>

struct NewsgroupData;
struct Newsrc;

inline constexpr std::size_t NEWSGROUP_DATA_RESERVE_SLACK = 4096;

void ensure_newsgroup_data_capacity(std::size_t count);
void unlock_newsrc(Newsrc *rp);

enum class NewsrcOpenResult
{
    FAILED,
    OPENED,
    BACKUP_FAILED
};

NewsrcOpenResult open_newsrc(Newsrc *rp);

void        parse_rcline(NewsgroupData *np);
char        command_char(std::string_view command);
std::string read_newsrc_prompt_command(std::string_view prompt, MinorMode newmode, std::string_view dflt);
void        print_prompt_command(std::string_view command);

#endif
