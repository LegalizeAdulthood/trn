/* SelectorSession.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/SelectorSession.h>

#include "rt-select-private.h"

#include <algorithm>
#include <cctype>
#include <config/common.h>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fmt/format.h>
#include <string>
#include <string_view>
#include <trn/addng.h>
#include <trn/artsrch.h>
#include <trn/bits.h>
#include <trn/cache.h>
#include <trn/color.h>
#include <trn/datasrc.h>
#include <trn/enum-flags.h>
#include <trn/final.h>
#include <trn/intrp.h>
#include <trn/kfile.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/ngsrch.h>
#include <trn/ngstuff.h>
#include <trn/nntp.h>
#include <trn/only.h>
#include <trn/opt.h>
#include <trn/OptionCatalog.h>
#include <trn/OptionDraft.h>
#include <trn/rcln.h>
#include <trn/rcstuff.h>
#include <trn/rt-page.h>
#include <trn/rt-select-internal.h>
#include <trn/rt-util.h>
#include <trn/rthread.h>
#include <trn/smisc.h>
#include <trn/Subject.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/univ.h>
#include <trn/util.h>
#include <util/util2.h>
#include <utility>
#include <variant>
#include <vector>

static constexpr std::string_view SPECIAL_CMD_LETTERS{R"(<+>^$!?&:/\hDEJLNOPqQRSUXYZ)"
                                                      "\n\r\t\033;"};

SelectorStateSaver::SelectorStateSaver() :
    mode(g_sel.mode),
    rereading(g_sel.rereading),
    exclusive(g_sel.exclusive),
    selected_count(g_selected_count),
    extra_commands(g_sel_session.extra_commands)
{
}

void SelectorStateSaver::restore()
{
    g_sel.exclusive = exclusive;
    g_sel.rereading = rereading;
    g_selected_count = selected_count;
    g_sel_session.extra_commands = extra_commands;
    g_bos_on_stop = true;
    if (g_sel.mode != mode)
    {
        g_sel.mode = mode;
        g_sel.set_selector(SM_MAGIC_NUMBER, SS_MAGIC_NUMBER);
        mode = SM_MAGIC_NUMBER;
    }
}

/// @brief Delays the unmarking of items based on the current selection mode.
///
/// This function processes the given item according to the current selection mode
/// (`g_sel.mode`) and delays the unmarking of articles, threads, or subjects as needed.
/// It handles different selection modes and applies the delay logic accordingly.
///
/// @param u The item to process, represented as a `Selection` structure.
/// @return `true` if the operation was performed successfully, `false` otherwise.
///
/// @globals
/// - g_sel.mode: Determines the current selection mode.
/// - g_sel.rereading: Used to decide whether to delay unmarking based on unread status.
///
static bool delay_return_item(Selection u)
{
    switch (g_sel.mode)
    {
    case SM_MULTIRC:
    case SM_ADD_GROUP:
    case SM_NEWSGROUP:
    case SM_OPTIONS:
    case SM_UNIVERSAL:
        return false;

    case SM_ARTICLE:
        u.ap->delay_unmark();
        break;

    default:
    {
        Article *ap;
        if (g_sel.mode == SM_THREAD)
        {
            for (ap = u.sp->first_art(); ap; ap = ap->next_article())
            {
                if (!!(ap->m_flags & AF_UNREAD) ^ g_sel.rereading)
                {
                    ap->delay_unmark();
                }
            }
        }
        else
        {
            for (ap = u.sp->m_articles; ap; ap = ap->m_subj_next)
            {
                if (!!(ap->m_flags & AF_UNREAD) ^ g_sel.rereading)
                {
                    ap->delay_unmark();
                }
            }
        }
        break;
    }
    }
    return true;
}

/// @brief Displays the current page of selectable items and updates the display state.
///
/// This function renders the current page of items for the selector, ensuring that
/// the display is updated appropriately. It handles clearing the screen, resetting
/// the item index if necessary, and displaying any status messages.
///
/// @globals
/// - g_sel and g_sel_page: Used by the existing page renderer.
/// - g_sel_page.item_index: Reset to 0 if it exceeds the number of items on the page.
/// - g_erase_screen, g_erase_each_line: Read for terminal clearing.
/// - g_msg: Read for status output; terminal helpers retain their side effects.
/// - g_term_col: Updated to the length of the displayed status message.
///
void SelectorSession::display()
{
    // Present a page of items to the user
    display_page();
    if (g_erase_screen && g_erase_each_line)
    {
        erase_line(true);
    }

    if (g_sel_page.item_index >= g_sel_page.page_item_cnt)
    {
        g_sel_page.item_index = 0;
    }

    if (disp_status_line == 1)
    {
        newline();
        fmt::print("{}", g_msg);
        g_term_col = static_cast<int>(g_msg.size());
        disp_status_line = 2;
    }
}

void SelectorSession::status_msg(std::string_view cp)
{
    if (g_can_home)
    {
        goto_xy(0, g_sel_page.last_line + 1);
    }
    else
    {
        newline();
    }
    if (!cp.empty())
    {
        std::fwrite(cp.data(), 1, cp.size(), stdout);
    }
    g_term_col = static_cast<int>(cp.size());
    goto_xy(0, g_sel_page.items[g_sel_page.item_index].line);
    std::fflush(stdout); // otherwise may not be visible
    disp_status_line = 2;
}

/// @brief Handles user input for the selector and processes commands or selections.
///
/// This function manages the input loop for the selector, allowing the user to
/// navigate, select, deselect, and perform actions on items. It processes various
/// commands, updates the display, and handles special cases such as ranges and
/// goto commands.
///
/// @return The character indicating the user's final action or selection.
///
/// @globals
/// - g_sel, g_sel_page, selection totals, and item flags: Updated through
///   the existing selection and page helpers.
/// - Terminal state, input buffering, and g_pushback: Keep existing helper
///   reads, writes, and output side effects.
/// - g_use_sel_num, g_sel_num_goto, g_in_ng: Read for input interpretation.
/// - g_msg: Read for status output.
/// - g_progress.mark: Updated to display the current spin character.
/// - g_sel_page.item_index: Updated to track the currently selected item index.
///
char SelectorSession::input()
{
    int j;
    int sel_number;

    // TRN proudly continues the state machine traditions of RN.
    // April 2, 1996: 28 gotos in this function.  Conversion to
    // structured programming is left as an exercise for the reader.
    //
    // If one immediately types a goto command followed by a dash ('-'),
    // the following will be the default action.
    //
    int action = '+';
    int range_start = -1; // One-based origin; -1 uses the current cursor.
reask_selector:
    // Prompt the user
    prompt();
position_selector:
    int got_dash = 0;
    int got_goto = 0;
    force_pos = -1;
    if (removed_prompt & RP_MOUSE_BAR)
    {
        g_mouse.draw_bar(g_tc_COLS, false);
        removed_prompt &= ~RP_MOUSE_BAR;
    }
    if (g_can_home)
    {
        goto_xy(0, g_sel_page.items[g_sel_page.item_index].line);
    }

reinp_selector:
    if (removed_prompt & RP_MOUSE_BAR)
    {
        goto position_selector; // (TRN considered harmful? :-)
    }
    // Grab some commands from the user
    std::fflush(stdout);
    eat_typeahead();
    if (g_use_sel_num)
    {
        g_progress.mark = '0' + (g_sel_page.item_index + 1) / 10; // first digit
    }
    else
    {
        g_progress.mark = g_sel_page.chars[g_sel_page.item_index];
    }
    const std::string command = read_selector_command(page_char, end_char, g_sel_page.at_end);
    int               ch = command.empty() ? '\0' : command.front();
    if (errno)
    {
        ch = Ctl('l');
    }
    if (disp_status_line == 2)
    {
        if (g_can_home)
        {
            goto_xy(0, g_sel_page.last_line + 1);
            erase_line(false);
            if (g_term_line == g_tc_LINES - 1)
            {
                removed_prompt |= RP_MOUSE_BAR;
            }
        }
        disp_status_line = 0;
    }
    if (ch == '-' && g_sel_page.page_item_cnt)
    {
        got_dash = 1;
        got_goto = 0; // right action is not clear if both are true
        if (g_can_home)
        {
            if (!input_pending())
            {
                j = range_start >= 0 ? range_start : g_sel_page.item_index + 1;
                if (g_use_sel_num)
                {
                    status_msg(fmt::format("Range: {}-", j));
                }
                else
                {
                    status_msg(fmt::format("Range: {}-", g_sel_page.chars[j - 1]));
                }
            }
        }
        else
        {
            std::putchar('-');
            std::fflush(stdout);
        }
        goto reinp_selector;
    }
    // allow the user to back out of a range or a goto with erase char
    if (ch == g_erase_char || ch == g_kill_char)
    {
        // later consider dingaling() if neither got_{dash,goto} is true
        got_dash = 0;
        got_goto = 0;
        // following if statement should be function
        if (disp_status_line == 2) // status was printed
        {
            if (g_can_home)
            {
                goto_xy(0, g_sel_page.last_line + 1);
                erase_line(false);
                if (g_term_line == g_tc_LINES - 1)
                {
                    removed_prompt |= RP_MOUSE_BAR;
                }
            }
            disp_status_line = 0;
        }
        goto position_selector;
    }
    if (ch == Ctl('g'))
    {
        got_goto = 1;
        got_dash = 0; // right action is not clear if both are true
        if (!input_pending())
        {
            if (g_use_sel_num)
            {
                status_msg("Go to number?");
            }
            else
            {
                status_msg("Go to letter?");
            }
        }
        goto reinp_selector;
    }
    if (g_sel.mode == SM_OPTIONS && (ch == '\r' || ch == '\n'))
    {
        ch = '.';
    }
    const std::size_t in_select = g_sel_page.chars.find(static_cast<char>(ch));
    if (g_use_sel_num && ch >= '0' && ch <= '9')
    {
        int ch_num1 = ch;
        // would be *very* nice to use wait_key_pause() here
        if (!input_pending())
        {
            if (got_dash)
            {
                j = range_start >= 0 ? range_start : g_sel_page.item_index + 1;
                status_msg(fmt::format("Range: {}-{}", j, static_cast<char>(ch)));
            }
            else
            {
                if (got_goto)
                {
                    status_msg(fmt::format("Go to number: {}", static_cast<char>(ch)));
                }
                else
                {
                    status_msg(fmt::format("{}", static_cast<char>(ch)));
                }
            }
        }
        // Consider cache_until_key() here.  The middle of typing a
        // number is a lousy time to delay, however.
        //
        ch = read_selector_numeric_continuation();
        if (disp_status_line == 2) // status was printed
        {
            if (g_can_home)
            {
                goto_xy(0, g_sel_page.last_line + 1);
                erase_line(false);
                if (g_term_line == g_tc_LINES - 1)
                {
                    removed_prompt |= RP_MOUSE_BAR;
                }
            }
            disp_status_line = 0;
        }
        if (ch == g_kill_char) // kill whole command in progress
        {
            got_goto = 0;
            got_dash = 0;
            goto position_selector;
        }
        if (ch == g_erase_char)
        {
            // Erase any first digit printed, but allow complex
            // commands to continue.  Spaces at end of message are
            // there to wipe out old first digit.
            //
            if (got_dash)
            {
                j = range_start >= 0 ? range_start : g_sel_page.item_index + 1;
                status_msg(fmt::format("Range: {}- ", j));
                goto reinp_selector;
            }
            if (got_goto)
            {
                status_msg("Go to number?  ");
                goto reinp_selector;
            }
            goto position_selector;
        }
        if (ch >= '0' && ch <= '9')
        {
            sel_number = ((ch_num1 - '0') * 10) + (ch - '0');
        }
        else
        {
            g_pushback.push(ch); // for later use
            sel_number = (ch_num1 - '0');
        }
        j = sel_number - 1;
        if ((j < 0) || (j >= g_sel_page.page_item_cnt))
        {
            dingaling();
            status_msg(fmt::format("No item {} on this page.", sel_number));
            goto position_selector;
        }
        else if (got_goto || (g_sel_num_goto && !got_dash))
        {
            // (but only do always-goto if there was not a dash)
            g_sel_page.item_index = j;
            range_start = j + 1;
            goto position_selector;
        }
        else if (got_dash)
        {
        }
        else if (g_sel_page.items[j].sel == 1)
        {
            action = (g_sel.rereading ? 'k' : '-');
        }
        else
        {
            action = '+';
        }
    }
    else if (in_select != std::string::npos && !g_use_sel_num)
    {
        j = static_cast<int>(in_select);
        if (j >= g_sel_page.page_item_cnt)
        {
            dingaling();
            status_msg(fmt::format("No item '{}' on this page.", static_cast<char>(ch)));
            goto position_selector;
        }
        else if (got_goto)
        {
            g_sel_page.item_index = j;
            range_start = j + 1;
            goto position_selector;
        }
        else if (got_dash)
        {
        }
        else if (g_sel_page.items[j].sel == 1)
        {
            action = (g_sel.rereading ? 'k' : '-');
        }
        else
        {
            action = '+';
        }
    }
    else if (ch == '*' && g_sel.mode == SM_ARTICLE)
    {
        if (!g_sel_page.page_item_cnt)
        {
            dingaling();
        }
        else
        {
            range_start = -1;
            Article *ap = g_sel_page.items[g_sel_page.item_index].u.ap;
            if (g_sel_page.items[g_sel_page.item_index].sel == 1)
            {
                ap->m_subj->deselect_subject();
            }
            else
            {
                ap->m_subj->select_subject(AUTO_KILL_NONE);
            }
            update_page();
        }
        goto position_selector;
    }
    else if (ch == 'y' || ch == '.' || ch == '*' || ch == Ctl('t'))
    {
        j = g_sel_page.item_index;
        if (g_sel_page.page_item_cnt && g_sel_page.items[j].sel == 1)
        {
            action = (g_sel.rereading ? 'k' : '-');
        }
        else
        {
            action = '+';
        }
        if (ch == Ctl('t'))
        {
            force_pos = j;
        }
    }
    else if (ch == 'k' || ch == 'j' || ch == ',')
    {
        j = g_sel_page.item_index;
        action = 'k';
    }
    else if (ch == 'm' || ch == '|')
    {
        j = g_sel_page.item_index;
        action = '-';
    }
    else if (ch == 'M' && g_in_ng)
    {
        j = g_sel_page.item_index;
        action = 'M';
    }
    else if (ch == '@')
    {
        range_start = -1;
        g_sel_page.item_index = 0;
        j = g_sel_page.page_item_cnt - 1;
        got_dash = 1;
        action = '@';
    }
    else if (ch == '[' || ch == 'p')
    {
        range_start = -1;
        if (--g_sel_page.item_index < 0)
        {
            g_sel_page.item_index = g_sel_page.page_item_cnt ? g_sel_page.page_item_cnt - 1 : 0;
        }
        goto position_selector;
    }
    else if (ch == ']' || ch == 'n')
    {
        range_start = -1;
        if (++g_sel_page.item_index >= g_sel_page.page_item_cnt)
        {
            g_sel_page.item_index = 0;
        }
        goto position_selector;
    }
    else
    {
        range_start = -1;
        ret = ch;
        switch (this->command(ch))
        {
        case DS_ASK:
            if (!clean_screen)
            {
                display();
                goto reask_selector;
            }
            if (removed_prompt & RP_NEWLINE)
            {
                carriage_return();
                goto reask_selector;
            }
            goto position_selector;

        case DS_DISPLAY:
            display();
            goto reask_selector;

        case DS_UPDATE:
            if (!clean_screen)
            {
                display();
                goto reask_selector;
            }
            if (disp_status_line == 1)
            {
                newline();
                fmt::print("{}", g_msg);
                g_term_col = static_cast<int>(g_msg.size());
                if (removed_prompt & RP_MOUSE_BAR)
                {
                    g_mouse.draw_bar(g_tc_COLS, false);
                    removed_prompt &= ~RP_MOUSE_BAR;
                }
                disp_status_line = 2;
            }
            update_page();
            if (g_can_home)
            {
                goto_xy(0, g_sel_page.last_line);
            }
            goto reask_selector;

        case DS_RESTART:
            return 'R'; // Restart

        case DS_QUIT:
            return 'Q'; // Quit

        case DS_STATUS:
            disp_status_line = 1;
            if (!clean_screen)
            {
                display();
                goto reask_selector;
            }
            status_msg(g_msg);

            if (!g_can_home)
            {
                newline();
            }
            if (removed_prompt & RP_NEWLINE)
            {
                goto reask_selector;
            }
            goto position_selector;
        }
    }

    if (!g_sel_page.page_item_cnt)
    {
        dingaling();
        goto position_selector;
    }

    // The user manipulated one of the letters -- handle it.
    if (!got_dash)
    {
        g_sel_page.item_index = j;
    }
    else
    {
        const int after_start = range_start >= 0 ? range_start : g_sel_page.item_index + 1;
        if (j < after_start)
        {
            g_sel_page.item_index = j;
            j = after_start - 1;
        }
    }

    if (++j == g_sel_page.page_item_cnt)
    {
        j = 0;
    }
    do
    {
        int sel = g_sel_page.items[g_sel_page.item_index].sel;
        if (g_can_home)
        {
            goto_xy(0, g_sel_page.items[g_sel_page.item_index].line);
        }
        if (action == '@')
        {
            if (sel == 2)
            {
                ch = (g_sel.rereading ? '+' : ' ');
            }
            else if (sel == 1)
            {
                ch = g_sel.rereading ? 'k' : '-';
            }
            else
            {
                ch = '+';
            }
        }
        else
        {
            ch = action;
        }
        switch (ch)
        {
        case '+':
            if (select_item(g_sel_page.items[g_sel_page.item_index].u))
            {
                output_sel(g_sel_page.item_index, 1, true);
            }
            break;

        case '-':
        case 'k':
        case 'M':
        {
            bool sel_reread_save = g_sel.rereading;
            if (ch == 'M')
            {
                delay_return_item(g_sel_page.items[g_sel_page.item_index].u);
            }
            g_sel.rereading = ch != '-';
            if (deselect_item(g_sel_page.items[g_sel_page.item_index].u))
            {
                output_sel(g_sel_page.item_index, ch == '-' ? 0 : 2, true);
            }
            g_sel.rereading = sel_reread_save;
            break;
        }
        }
        if (g_can_home)
        {
            carriage_return();
        }
        std::fflush(stdout);
        if (++g_sel_page.item_index == g_sel_page.page_item_cnt)
        {
            g_sel_page.item_index = 0;
        }
    } while (g_sel_page.item_index != j);
    range_start = g_sel_page.item_index ? g_sel_page.item_index : g_sel_page.page_item_cnt;
    if (force_pos >= 0)
    {
        g_sel_page.item_index = force_pos;
    }
    if (g_term_line >= g_sel_page.last_line)
    {
        display();
        goto reask_selector;
    }
    goto position_selector;
}

/// @brief Displays the prompt for the selector, including the current selection state and mode.
///
/// This function constructs and displays the prompt line for the selector, showing
/// information such as the current selection mode, sort order, and progress through
/// the items. It also handles drawing the mouse bar and updating the terminal column.
///
/// @globals
/// - g_sel, g_sel_page, g_in_ng: Read for mode and page progress.
/// - g_mail_call: Interpolated with existing mail and interpreter side effects.
/// - Terminal capabilities, mouse-bar state, and g_color: Used for output.
/// - g_term_col: Updated to the length of the displayed prompt message.
///
void SelectorSession::prompt()
{
    g_mouse.draw_bar(g_tc_COLS, false);
    if (g_can_home)
    {
        goto_xy(0, g_sel_page.last_line);
    }
#ifdef MAIL_CALL
    set_mail(false);
#endif
    const std::string page_prompt =
        g_sel_page.at_end ? fmt::format("{} [{}{}] --", !g_sel_page.prior_obj_cnt ? "All" : "Bot", end_char, page_char)
                          : fmt::format("{}{}% [{}{}] --", !g_sel_page.prior_obj_cnt ? "Top " : "",
                                        static_cast<long>((g_sel_page.prior_obj_cnt + g_sel_page.page_obj_cnt) * 100 /
                                                          g_sel_page.total_obj_cnt),
                                        page_char, end_char);
    const std::string mail_call = do_interp(g_mail_call);
    const std::string prompt =
        fmt::format("{}-- {} {} ({}{} order) -- {}", mail_call,
                    g_sel.group_listing          ? "Browse"
                    : g_sel.exclusive && g_in_ng ? "SELECTED"
                                                 : "Select",
                    g_sel.mode_string, g_sel.direction < 0 ? "reverse " : "", g_sel.sort_string, page_prompt);
    g_color.print(COLOR_CMD, prompt);
    g_term_col = static_cast<int>(prompt.size());
    removed_prompt = RP_NONE;
}

/// @brief Process a single selector command and update selector state.
///
/// Interprets the provided command character, executes the corresponding
/// selector action (navigation, inline commands, delegated handlers), and
/// returns a DisplayState value that tells the caller how to proceed
/// (redraw, ask, quit, restart, etc.).
///
/// @param ch Command character (from user input or synthesized).
/// @return DisplayState directing the selector loop (DS_DISPLAY, DS_ASK,
///         DS_QUIT, DS_RESTART, DS_STATUS, DS_DO_COMMAND, DS_ERROR).
///
/// @globals
/// Navigation, selection, input, mail checks, and command execution retain
/// their existing global side effects. SelectorStateSaver retains
/// its global policy, count, callback, and terminal restoration boundaries.
/// This function directly sets or modifies these global variables:
/// - `g_term_scrolled`
/// - `g_page_line`
/// - `g_newsgroup_ptr` (may be set to `nullptr` when no newsgroup selected)
/// - `g_output_chase_phrase`
/// - `g_sel_page.item_index`
/// - `g_one_command`
/// - `g_msg`
///
DisplayState SelectorSession::command(char_int ch)
{
    DisplayState ret;
    if (g_can_home)
    {
        goto_xy(0, g_sel_page.last_line);
    }
    clean_screen = true;
    g_term_scrolled = 0;
    g_page_line = 1;
    if (g_sel.mode == SM_NEWSGROUP)
    {
        if (g_sel_page.item_index < g_sel_page.page_item_cnt)
        {
            set_newsgroup(g_sel_page.items[g_sel_page.item_index].u.np);
        }
        else
        {
            g_newsgroup_ptr = nullptr;
        }
    }
do_command:
    g_output_chase_phrase = true;
    switch (ch)
    {
    case '>':
        g_sel_page.item_index = 0;
        if (g_sel_page.next_page())
        {
            return DS_DISPLAY;
        }
        break;

    case '<':
        g_sel_page.item_index = 0;
        if (g_sel_page.prev_page())
        {
            return DS_DISPLAY;
        }
        break;

    case '^':
    case Ctl('r'):
        g_sel_page.item_index = 0;
        if (g_sel_page.first_page())
        {
            return DS_DISPLAY;
        }
        break;

    case '$':
        g_sel_page.item_index = 0;
        if (g_sel_page.last_page())
        {
            return DS_DISPLAY;
        }
        break;

    case Ctl('l'):
        return DS_DISPLAY;

    case Ctl('^'):
        erase_line(false); // erase the prompt
        removed_prompt |= RP_NEWLINE;
#ifdef MAIL_CALL
        set_mail(true); // force a mail check
#endif
        break;

    case '\r':
    case '\n':
        if (!g_selected_count && g_sel_page.page_item_cnt)
        {
            if (g_sel.rereading || g_sel_page.items[g_sel_page.item_index].sel != 2)
            {
                select_item(g_sel_page.items[g_sel_page.item_index].u);
            }
        }
        return DS_QUIT;

    case 'Z':
    case '\t':
        return DS_QUIT;

    case 'q':
    case 'Q':
    case '+':
    case '`':
        return DS_QUIT;

    case Ctl('Q'):
    case '\033':
        this->ret = '\033';
        return DS_QUIT;

    case '\b':
    case '\177':
        return DS_QUIT;

    case Ctl('k'):
        edit_kill_file();
        return DS_DISPLAY;

    case '&':
    case '!':
    {
        erase_line(g_mouse.bar_cnt > 0); // erase the prompt
        removed_prompt = RP_ALL;
        const std::string command = finish_selector_command(ch, true);
        if (command.empty()) // get rest of command
        {
            if (clean_screen)
            {
                break;
            }
        }
        else
        {
            SelectorStateSaver selector_saver;
            g_one_command = true;
            perform(command, false);
            g_one_command = false;
            if (g_term_line != g_sel_page.last_line + 1 || g_term_scrolled)
            {
                clean_screen = false;
            }
            selector_saver.restore();
            if (!selector_saver.mode)
            {
                return DS_RESTART;
            }
            if (clean_screen)
            {
                erase_line(false);
                return DS_ASK;
            }
        }
        ch = another_command(1);
        if (ch != '\0')
        {
            goto do_command;
        }
        return DS_DISPLAY;
    }

    case 'v':
        newline();
        trn_version();
        ch = another_command(1);
        if (ch != '\0')
        {
            goto do_command;
        }
        return DS_DISPLAY;

    case '\\':
        erase_line(g_mouse.bar_cnt > 0); // erase the prompt
        removed_prompt = RP_ALL;
        if (g_sel.mode == SM_NEWSGROUP)
        {
            fmt::print("[{}] Cmd: ", g_newsgroup_ptr ? g_newsgroup_ptr->rc_line() : std::string_view{"*End*"});
        }
        else
        {
            fmt::print("Cmd: ");
        }
        std::fflush(stdout);
        ch = read_selector_escaped_command();
        if (ch == '\\')
        {
            goto the_default;
        }
        if (ch != ' ' && ch != '\n' && ch != '\r')
        {
            goto do_command;
        }
        if (clean_screen)
        {
            erase_line(false);
            break;
        }
        ch = another_command(1);
        if (ch != '\0')
        {
            goto do_command;
        }
        return DS_DISPLAY;

the_default:
    default:
        ret = extra_commands(ch);
        switch (ret)
        {
        case DS_ERROR:
            break;

        case DS_DO_COMMAND:
            ch = this->ret;
            goto do_command;

        default:
            return ret;
        }
        g_msg = "Type ? for help.";
        settle_down();
        if (clean_screen)
        {
            return DS_STATUS;
        }
        fmt::print("\n{}\n", g_msg);
        ch = another_command(1);
        if (ch != '\0')
        {
            goto do_command;
        }
        return DS_DISPLAY;
    }
    return DS_ASK;
}

/// @brief Handles additional command input for the selector loop.
///
/// This function reads a single character from the user (or from the input buffer),
/// determines if it is a special selector command or a selection character, and
/// processes it accordingly. If the command is recognized as a special command,
/// it sets `ret` and returns the character; otherwise, it pushes the character
/// for later processing and returns '\0'.
///
/// @param ch The initial command character or indicator for input (may be 0 or 1 to trigger input).
/// @return The processed command character if handled, or '\0' if deferred.
///
/// @globals
/// - g_sel_page.chars: Read to distinguish selection characters.
/// - g_pushback: Receives deferred command input.
/// - Follow-up input retains read_tty_char/pause_get_cmd side effects.
///
char SelectorSession::another_command(char_int ch)
{
    bool skip_q = !ch;
    if (ch < 0)
    {
        return 0;
    }
    ch = read_selector_followup_command(ch);
    if (ch != 0 && ch != '\n' && ch != '\r' && (!skip_q || ch != 'q'))
    {
        if (ch > 0)
        {
            // try to optimize the screen update for some commands.
            if (g_sel_page.chars.find(static_cast<char>(ch)) == std::string::npos //
                && (SPECIAL_CMD_LETTERS.find(static_cast<char>(ch)) != std::string_view::npos || ch == Ctl('k')))
            {
                ret = ch;
                return ch;
            }
            g_pushback.push(ch | 0200);
        }
    }
    return '\0';
}
