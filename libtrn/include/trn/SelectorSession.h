/* trn/SelectorSession.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_SELECTOR_SESSION_H
#define TRN_SELECTOR_SESSION_H

#include <config/config2.h>
#include <trn/enum-flags.h>
#include <trn/SelectorPolicy.h>

#include <string_view>

enum DisplayState
{
    DS_ASK = 1,
    DS_UPDATE,
    DS_DISPLAY,
    DS_RESTART,
    DS_STATUS,
    DS_QUIT,
    DS_DO_COMMAND,
    DS_ERROR
};

enum RemovedPrompt
{
    RP_NONE = 0,
    RP_MOUSE_BAR = 1,
    RP_NEWLINE = 2,
    RP_ALL = 3,
};
DECLARE_FLAGS_ENUM(RemovedPrompt, int);

using SelectorCommand = DisplayState(char_int ch);

struct SelectorSession
{
    char             ret{};
    char             page_char{};
    char             end_char{};
    int              disp_status_line{};
    bool             clean_screen{};
    RemovedPrompt    removed_prompt{};
    int              force_pos{};
    SelectorCommand *extra_commands{};

    DisplayState command(char_int ch);
    char         input();

    // TODO: private
    char another_command(char_int ch);
    void status_msg(std::string_view cp);
    void prompt();
    void display();
};

#endif
