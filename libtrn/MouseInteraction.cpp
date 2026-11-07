/* MouseInteraction.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/MouseInteraction.h>

#include <config/common.h>
#include <cstdio>
#include <fmt/format.h>
#include <string>
#include <string_view>
#include <trn/art.h>
#include <trn/color.h>
#include <trn/intrp.h>
#include <trn/rt-select.h>
#include <trn/size_cast.h>
#include <trn/terminal.h>
#include <trn/util.h>
#include <util/util2.h>

#ifdef HAS_TERMLIB

struct MouseButtonDisplay
{
    std::string text;
    std::string highlight;
    int         highlight_col{};
    int         width{};
};

static MouseButtonDisplay mouse_button_display(const MouseButton &button)
{
    MouseButtonDisplay display;
    if (button.has_label)
    {
        display.text = button.label;
        const std::size_t highlight_start = display.text.find_first_not_of(' ');
        if (highlight_start != std::string::npos)
        {
            const std::size_t highlight_end = display.text.find(' ', highlight_start);
            display.highlight_col = static_cast<int>(highlight_start);
            display.highlight = display.text.substr(highlight_start, highlight_end - highlight_start);
        }
    }
    else
    {
        switch (button.command.size())
        {
        case 0:
            display.text = "   ";
            display.highlight_col = 1;
            break;

        case 1:
        case 2:
            display.text = " " + button.command + " ";
            display.highlight_col = 1;
            display.highlight = button.command;
            break;

        case 3:
        case 4:
            display.text = button.command;
            display.highlight = button.command;
            break;

        default:
            display.text = button.command.substr(0, 5);
            display.highlight = display.text;
            break;
        }
    }
    display.width = static_cast<int>(display.text.size()) + 1;
    return display;
}

static int mouse_button_bar_width(const MouseButtonList &buttons)
{
    int width = 0;
    for (const MouseButton &button : buttons)
    {
        width += mouse_button_display(button).width;
    }
    return width;
}

void MouseInteraction::check()
{
    bar_cnt = 0;
    bar_width = 0;
    if (use_mouse)
    {
        bool      turn_it_on;
        MinorMode mmode = g_mode;
        if (g_general_mode == GM_PROMPT)
        {
            turn_it_on = true;
            mmode = MM_NONE;
        }
        else if (g_general_mode == GM_INPUT || g_general_mode == GM_PROMPT ||
                 (g_muck_up_clear && g_general_mode != GM_SELECTOR))
        {
            turn_it_on = false;
        }
        else
        {
            const std::string mouse_modes = do_interp(modes);
            turn_it_on = mouse_modes.find(static_cast<char>(g_mode)) != std::string::npos;
        }
        if (turn_it_on)
        {
            switch (mmode)
            {
            case MM_NEWSRC_SELECTOR:
                bar_btns = &g_newsrc_sel_btns;
                break;

            case MM_ADD_GROUP_SELECTOR:
                bar_btns = &g_add_sel_btns;
                break;

            case MM_OPTION_SELECTOR:
                bar_btns = &g_option_sel_btns;
                break;

            case MM_THREAD_SELECTOR:
                bar_btns = &g_news_sel_btns;
                break;

            case MM_NEWSGROUP_SELECTOR:
                bar_btns = &g_newsgroup_sel_btns;
                break;

            case MM_ARTICLE:
            case MM_PAGER:
                bar_btns = &g_art_pager_btns;
                break;

            case MM_UNIVERSAL:
                bar_btns = &g_univ_sel_btns;
                break;

            default:
                bar_btns = nullptr;
                break;
            }
            if (bar_btns != nullptr)
            {
                bar_cnt = size_cast<int>(*bar_btns);
                bar_width = mouse_button_bar_width(*bar_btns);
            }
            on();
        }
        else
        {
            off();
        }
        is_down = false;
    }
}

void MouseInteraction::on()
{
    if (!is_on)
    {
        // save old highlight mouse tracking and enable mouse tracking
        fmt::print("\033[?1001s\033[?1000h");
        std::fflush(stdout);
        is_on = true;
    }
}

void MouseInteraction::off()
{
    if (is_on)
    {
        // disable mouse tracking and restore old highlight mouse tracking
        fmt::print("\033[?1000l\033[?1001r");
        std::fflush(stdout);
        is_on = false;
    }
}

void MouseInteraction::draw_bar(int limit, bool restore_cursor)
{
    int save_col = g_term_col;
    int save_line = g_term_line;

    bar_width = 0;
    if (bar_btns == nullptr || bar_cnt == 0)
    {
        return;
    }

    bar_width = mouse_button_bar_width(*bar_btns);
    bar_start = 0;

    while (bar_width > limit && bar_start < bar_cnt)
    {
        const MouseButtonDisplay display = mouse_button_display((*bar_btns)[static_cast<std::size_t>(bar_start)]);
        bar_width -= display.width;
        bar_start++;
    }

    goto_xy(g_tc_COLS - bar_width - 1, g_tc_LINES - 1);
    for (int i = bar_start; i < bar_cnt; i++)
    {
        const MouseButtonDisplay display = mouse_button_display((*bar_btns)[static_cast<std::size_t>(i)]);
        std::putchar(' ');
        g_color.print(COLOR_MOUSE, display.text);
    }
    g_term_col = g_tc_COLS - 1;
    if (restore_cursor)
    {
        goto_xy(save_col, save_line);
    }
}

void MouseInteraction::input(const char *cp)
{
    if (cp[2] < ' ' || cp[2] > ' ' + 3)
    {
        return;
    }
    int btn = (cp[2] & 3);
    int x = cp[1] - 33;
    int y = cp[0] - 33;

    if (btn != 3)
    {
        double this_time = current_time();
        if (last_btn == btn && last_y == y && this_time - last_time <= 0.75 //
            && (last_x == x || last_x == x - 1 || last_x == x + 1))
        {
            btn |= 4;
        }
        last_time = this_time;
        last_btn = (btn & 3);
        last_x = x;
        last_y = y;
        is_down = true;
    }
    else
    {
        if (!is_down)
        {
            return;
        }
        is_down = false;
    }

    if (g_general_mode == GM_SELECTOR)
    {
        selector_mouse(btn, x, y, last_btn, last_x, last_y);
    }
    else if (g_mode == MM_ARTICLE || g_mode == MM_PAGER)
    {
        pager_mouse(btn, x, y, last_btn, last_x, last_y);
    }
    else
    {
        g_pushback.push(' ');
    }
}

bool MouseInteraction::check_bar(int btn, int x, int y, int btn_clk, int x_clk, int y_clk)
{
    int col = g_tc_COLS - bar_width;

    if (bar_btns != nullptr && bar_width != 0 && btn_clk == 0 && y_clk == g_tc_LINES - 1 //
        && (x_clk -= col - 1) > 0)
    {
        x -= col - 1;
        for (int button_index = bar_start; button_index < bar_cnt; button_index++)
        {
            const MouseButton       &button = (*bar_btns)[static_cast<std::size_t>(button_index)];
            const MouseButtonDisplay display = mouse_button_display(button);
            if (x_clk < display.width)
            {
                int tcol = g_term_col;
                int tline = g_term_line;
                goto_xy(col + display.highlight_col, g_tc_LINES - 1);
                if (btn == 3)
                {
                    g_color.object(COLOR_MOUSE, true);
                }
                for (const char ch : display.highlight)
                {
                    g_term_col++;
                    std::putchar(ch);
                }
                if (btn == 3)
                {
                    g_color.pop(); // of COLOR_MOUSE
                }
                goto_xy(tcol, tline);
                std::fflush(stdout);
                if (btn == 3 && x > 0 && x < display.width)
                {
                    push_string(button.command, 0);
                }
                break;
            }
            if (!(x_clk -= display.width))
            {
                break;
            }
            x -= display.width;
            col += display.width;
        }
        return true;
    }
    return false;
}

#endif // HAS_TERMLIB
