/* trn/rt-select.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_RT_SELECT_H
#define TRN_RT_SELECT_H

#include <config/config2.h>
#include <trn/addng.h>
#include <trn/enum-flags.h>
#include <trn/help.h>
#include <trn/rcstuff.h>
#include <trn/SelectorPolicy.h>

#include <string>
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

extern SelectorSession   g_sel_session;
extern SelectorPolicy    g_sel;
extern ArticleUnread     g_selected_count;
extern int               g_selected_subj_cnt;
extern int               g_added_articles;
extern int               g_keep_the_group_static; // -K
extern std::string       g_newsrc_sel_cmds;
extern std::string       g_add_sel_cmds;
extern std::string       g_newsgroup_sel_cmds;
extern std::string       g_news_sel_cmds;
extern std::string       g_option_sel_cmds;
extern bool              g_use_sel_num;
extern bool              g_sel_num_goto;

void set_selector_commands(std::string &commands, std::string_view value);
char selector_end_command(std::string_view commands);
char selector_page_command(std::string_view commands);
char article_selector(char_int cmd);
char multirc_selector();
char newsgroup_selector();
char add_group_selector(GetNewsgroupFlags flags);
char option_selector();
char universal_selector();
void selector_mouse(int btn, int x, int y, int btn_clk, int x_clk, int y_clk);
int  univ_visit_group(std::string_view group_name);
void univ_visit_help(HelpLocation where);

#endif
