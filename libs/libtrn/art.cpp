/* art.cpp
 * vi: set sw=4 ts=8 ai sm noet :
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/art-internal.h>

#include <config/common.h>
#include <config/env.h>
#include <trn/artio.h>
#include <trn/artstate.h>
#include <trn/backpage.h>
#include <trn/bits.h>
#include <trn/cache.h>
#include <trn/charsubst.h>
#include <trn/color.h>
#include <trn/CompiledRegex.h>
#include <trn/datasrc.h>
#include <trn/final.h>
#include <trn/head.h>
#include <trn/help.h>
#include <trn/intrp.h>
#include <trn/kfile.h>
#include <trn/mime.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/ngstuff.h>
#include <trn/nntp.h>
#include <trn/rcstuff.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/rt-wumpus.h>
#include <trn/rthread.h>
#include <trn/SearchPattern.h>
#include <trn/string-algos.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/utf.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>

#include <fmt/format.h>
#include <fmt/printf.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

ArticlePager    g_pager;                  //
ArticleLine     g_first_view{};           //
ArticlePosition g_raw_art_size{};         // size in bytes of raw article
ArticlePosition g_art_size{};             // size in bytes of article
std::string     g_art_line;               // place for article lines
bool            g_reread{};               // consider current art temporarily unread?
bool            g_old_subject{};          // not 1st art in subject thread
bool            g_do_hiding{true};        // hide header lines with -h?
bool            g_rotate{};               // has rotation been requested?
std::string     g_first_line;             // g_pager.special first line?
SearchPattern   g_hide_line;              // custom line hiding?
SearchPattern   g_page_stop;              // custom page terminator?
bool            g_dont_filter_control{};  // -j

// On click:
//    btn = 0 (left), 1 (middle), or 2 (right) + 4 if double-clicked;
//    x = 0 to g_tc_COLS-1; y = 0 to g_tc_LINES-1;
//    btn_clk = 0, 1, or 2 (no 4); x_clk = x; y_clk = y.
// On release:
//    btn = 3; x = released x; y = released y;
//    btn_clk = click's 0, 1, or 2; x_clk = clicked x; y_clk = clicked y.
//
void pager_mouse(int btn, int x, int y, int btn_clk, int x_clk, int y_clk)
{
    if (g_mouse.check_bar(btn, x, y, btn_clk, x_clk, y_clk))
    {
        return;
    }

    if (btn != 3)
    {
        return;
    }

    Article *ap = g_tree_view.get_artp(x_clk, y_clk + g_pager.top_line.value_of() + 1 + g_term_scrolled);
    if (ap && ap != g_tree_view.get_artp(x, y + g_pager.top_line.value_of() + 1 + g_term_scrolled))
    {
        return;
    }

    switch (btn_clk)
    {
    case 0:
        if (ap)
        {
            if (ap == g_nav.target.art)
            {
                return;
            }
            g_nav.target = {ap->article_num(), ap};
            g_reread = true;
            g_pushback.push(Ctl('r'));
        }
        else if (y > g_tc_LINES/2)
        {
            g_pushback.push(' ');
        }
        else if (g_pager.top_line != -1)
        {
            g_pushback.push('b');
        }
        break;

    case 1:
        if (ap)
        {
            select_sub_thread(ap, AUTO_KILL_NONE);
            g_pager.special = true;
            g_pager.special_lines = 1;
            g_pushback.push(Ctl('r'));
        }
        else if (y > g_tc_LINES/2)
        {
            g_pushback.push('\n');
        }
        else if (g_pager.top_line != -1)
        {
            g_pushback.push('B');
        }
        break;

    case 2:
        if (ap)
        {
            kill_sub_thread(ap, AUTO_KILL_NONE);
            g_pager.special = true;
            g_pager.special_lines = 1;
            g_pushback.push(Ctl('r'));
        }
        else if (y > g_tc_LINES/2)
        {
            g_pushback.push('n');
        }
        else
        {
            g_pushback.push(Ctl('r'));
        }
        break;
    }
}
