/* rt-select-private.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_RT_SELECT_PRIVATE_H
#define TRN_RT_SELECT_PRIVATE_H

#include <trn/SelectorPage.h>
#include <trn/SelectorSession.h>

#include <string>

struct SelectorStateSaver
{
    SelectorStateSaver();
    void restore();

    SelectionMode          mode;
    const bool             rereading;
    const bool             exclusive;
    ArticleUnread          selected_count;
    SelectorCommand *const extra_commands;
};

bool        select_item(Selection u);
bool        deselect_item(Selection u);
std::string read_selector_command(char page_command, char end_command, bool at_end);
char        read_selector_escaped_command();
char        read_selector_numeric_continuation();
char        read_selector_followup_command(char_int ch);
std::string finish_selector_command(char_int ch, bool donewline);

#endif
