/* rcstuff-internal.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_RCSTUFF_INTERNAL_H
#define TRN_RCSTUFF_INTERNAL_H

#include <trn/terminal.h>

#include <string>
#include <string_view>

struct NewsgroupData;

void        parse_rcline(NewsgroupData *np);
char        command_char(std::string_view command);
std::string read_newsrc_prompt_command(std::string_view prompt, MinorMode newmode, std::string_view dflt);
void        print_prompt_command(std::string_view command);

#endif
