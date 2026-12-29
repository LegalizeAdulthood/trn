/* sdisp.cpp
 *
 * display stuff
 */
// This file Copyright 1992 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/sdisp.h>

#include <config/common.h>
#include <config/term_caps.h>
#include <trn/ng.h> // g_mailcall
#include <trn/sadisp.h>
#include <trn/scan.h>
#include <trn/smisc.h>
#include <trn/sorder.h>
#include <trn/terminal.h>

#include <fmt/format.h>

#include <cstdio>

int  g_scr_height{}; // height of screen in characters
int  g_scr_width{};  // width of screen in characters
bool g_s_resized{};  // has the window been resized?

static void s_ref_entry(int line, int jump);
static void s_refresh_bot();
static void s_refresh_description(int line);
static void s_refresh_ent_zone();
static void s_refresh_status(int line);
static void s_refresh_top();

void s_goxy(int x, int y)
{
    put_term_sequence(cursor_motion(x, y).c_str(), 1, put_char);
}

// Print a string with the placing of the page and mail status.
// sample: "(mail)-MIDDLE-"
// Good for most bottom status bars.
//
void s_mail_and_place()
{
    bool previous;
    bool next;

#ifdef MAIL_CALL
    set_mail(false);             // another chance to check mail
    fmt::print("{}", g_mail_call);
#endif // MAILCALL
    // print page status wrt all entries
    previous = (0 != g_art_scan.prev_elig(g_art_scan.page_ents[0].ent_num));
    next = (0 != g_art_scan.next_elig(g_art_scan.page_ents[g_art_scan.bot_ent].ent_num));
    if (previous && next)
    {
        fmt::print("-MIDDLE-"); // middle of entries
    }
    else if (next && !previous)
    {
        fmt::print("-TOP-");
    }
    else if (previous && !next)
    {
        fmt::print("-BOTTOM-");
    }
    else // !previous && !next
    {
        fmt::print("-ALL-");
    }
}

static void s_refresh_top()
{
    home_cursor();
    switch (g_art_scan.cur_type)
    {
    case S_ART:
        sa_refresh_top();
        break;
    }
    g_art_scan.ref_top = false;
}

static void s_refresh_bot()
{
    // if bottom bar exists, then it is at least one character high...
    s_goxy(0, g_tc_LINES - g_art_scan.bot_lines);
    switch (g_art_scan.cur_type)
    {
    case S_ART:
        sa_refresh_bot();
        break;
    }
    g_art_scan.ref_bot = false;
}

// refresh both status and description
static void s_refresh_ent_zone()
{
    int start;          // starting page_arts index to refresh...

    if (g_art_scan.ref_status < g_art_scan.ref_desc)
    {
        // refresh status characters up to (not including) desc_line
        for (int i = g_art_scan.ref_status; i <= g_art_scan.bot_ent && i < g_art_scan.ref_desc; i++)
        {
            s_refresh_description(i);
        }
        start = g_art_scan.ref_desc;
    }
    else
    {
        for (int i = g_art_scan.ref_desc; i <= g_art_scan.bot_ent && i < g_art_scan.ref_status; i++)
        {
            s_refresh_status(i);
        }
        start = g_art_scan.ref_status;
    }
    for (int i = start; i <= g_art_scan.bot_ent; i++)
    {
        s_ref_entry(i,i==start);
    }
    // clear to end of screen
    clear_rest();
    // now we need to redraw the bottom status line
    g_art_scan.ref_bot = true;
    g_art_scan.ref_status = -1;
    g_art_scan.ref_desc = -1;
}

void s_place_ptr()
{
    s_goxy(g_art_scan.status_cols, g_art_scan.top_lines + g_art_scan.page_ents[g_art_scan.ptr_page_line].start_line);
    std::putchar('>');
    std::fflush(stdout);
}

// refresh the status line for an article on screen page
// note: descriptions will not (for now) be individually refreshable
static void s_refresh_status(int line)
{
    long ent = g_art_scan.page_ents[line].ent_num;
    TRN_ASSERT(line <= g_art_scan.bot_ent); // better be refreshing on-page
    s_goxy(0, g_art_scan.top_lines + g_art_scan.page_ents[line].start_line);
    int j = g_art_scan.page_ents[line].lines;
    for (int i = 1; i <= j; i++)
    {
        fmt::print("{}\n", s_get_statchars(ent, i));
    }
    std::fflush(stdout);
}

static void s_refresh_description(int line)
{
    long ent = g_art_scan.page_ents[line].ent_num;
    TRN_ASSERT(line <= g_art_scan.bot_ent); // better be refreshing on-page
    int startline = g_art_scan.top_lines + g_art_scan.page_ents[line].start_line;
    int j = g_art_scan.page_ents[line].lines;
    for (int i = 1; i <= j; i++)
    {
        s_goxy(g_art_scan.status_cols + g_art_scan.cursor_cols, (i - 1) + startline);
        // allow flexible format later?
        if (g_art_scan.item_num_cols)
        {
            if (i == 1) // first description line
            {
                if (line < 99)
                {
                    fmt::print("{:2} ", line + 1);
                }
                else
                {
                    fmt::print("** "); // too big
                }
            }
            else
            {
                fmt::print("   ");
            }
        }
        fmt::print("{}", s_get_desc(ent, i, true));
        erase_eol();
        std::putchar('\n');
    }
    std::fflush(stdout);
}

//int jump;     // true means that the cursor should be positioned
static void s_ref_entry(int line, int jump)
{
    long ent = g_art_scan.page_ents[line].ent_num;
    TRN_ASSERT(line <= g_art_scan.bot_ent); // better be refreshing on-page
    if (jump)
    {
        s_goxy(0, g_art_scan.top_lines + g_art_scan.page_ents[line].start_line);
    }
    int j = g_art_scan.page_ents[line].lines;
    for (int i = 1; i <= j; i++)
    {
        // later replace middle with variable #spaces routine
        fmt::print("{}  ", s_get_statchars(ent, i));
        if (g_art_scan.item_num_cols)
        {
            if (i == 1) // first description line
            {
                if (line < 99)
                {
                    fmt::print("{:2} ", line + 1);
                }
                else
                {
                    fmt::print("** "); // too big
                }
            }
            else
            {
                fmt::print("   ");
            }
        }
        fmt::print("{}", s_get_desc(ent, i, true));
        erase_eol();
        std::putchar('\n');
    }
}

void s_rub_ptr()
{
    rubout();
}

void s_refresh()
{
    if (g_art_scan.ref_all)
    {
        clear();        // make a clean slate
        g_art_scan.ref_desc = 0;
        g_art_scan.ref_status = 0;
    }
    if ((g_art_scan.ref_all || g_art_scan.ref_top) && g_art_scan.top_lines > 0)
    {
        s_refresh_top();
    }
    if (g_art_scan.ref_all || ((g_art_scan.ref_status >= 0) && (g_art_scan.ref_desc >= 0)))
    {
        s_refresh_ent_zone();
    }
    else
    {
        if (g_art_scan.ref_status >= 0)
        {
            for (int i = g_art_scan.ref_status; i <= g_art_scan.bot_ent; i++)
            {
                s_refresh_status(i);
            }
        }
        if (g_art_scan.ref_desc >= 0)
        {
            for (int i = g_art_scan.ref_desc; i <= g_art_scan.bot_ent; i++)
            {
                s_refresh_description(i);
            }
        }
    }
    g_art_scan.ref_status = -1;
    g_art_scan.ref_desc = -1;
    if ((g_art_scan.ref_all || g_art_scan.ref_bot) && g_art_scan.bot_lines > 0)
    {
        s_refresh_bot();
    }
    g_art_scan.ref_all = false;
}

int s_init_screen()
{
    // check to see if term is too dumb: if so, return non-zero

    // set scr_{height,width}
    // return 0 if all went well

    g_scr_height = g_tc_LINES;
    g_scr_width = g_tc_COLS;
    if (g_scr_height > 2 && g_scr_width > 1)    // current dependencies
    {
        return 0;       // everything is OK.
    }
    return 1;   // we can't play with this...
}

// screen-refresh the status if on-page
void s_ref_status_on_page(long ent)
{
    for (int i = 0; i <= g_art_scan.bot_ent; i++)
    {
        if (g_art_scan.page_ents[i].ent_num == ent)
        {
            s_refresh_status(i);
        }
    }
}

void s_resize_win()
{
}
