/* ProgressDisplay.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/ProgressDisplay.h>

#include <cctype>
#include <config/common.h>
#include <cstdio>
#include <ctime>
#include <fmt/format.h>
#include <string>
#include <trn/artio.h>
#include <trn/cache.h>
#include <trn/charsubst.h>
#include <trn/intrp.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/Subject.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/utf.h>
#include <trn/util.h>
#include <util/util2.h>

// Modified version of a spinner originally found in Clifford Adams' strn.

void ProgressDisplay::set_spin(SpinMode mode)
{
    switch (mode)
    {
    case SPIN_FOREGROUND:
    case SPIN_BACKGROUND:
    case SPIN_BAR_GRAPH:
        if (!level++)
        {
            art = g_art_input.open_art;
            if (art != 0 && g_art_input.fp)
            {
                tell = tell_art();
            }
            count = 0;
            place = 0;
        }
        if (this->mode == SPIN_BAR_GRAPH)
        {
            mode = SPIN_BAR_GRAPH;
        }
        if (mode == SPIN_BAR_GRAPH)
        {
            if (this->mode != SPIN_BAR_GRAPH)
            {
                marks = (g_verbose ? 25 : 10);
                fmt::print(" [{:>{}}]", "", marks);
                for (int i = marks + 1; i--;)
                {
                    backspace();
                }
                std::fflush(stdout);
            }
            pos = 0;
        }
        chars = "|/-\\";
        this->mode = mode;
        break;

    case SPIN_POP:
    case SPIN_OFF:
        if (this->mode == SPIN_BAR_GRAPH)
        {
            level = 1;
            spin(10000);
            if (count >= todo)
            {
                mark = ']';
            }
            count--;
            this->mode = SPIN_FOREGROUND;
        }
        if (mode == SPIN_POP && --level > 0)
        {
            break;
        }
        level = 0;
        if (place) // we have spun at least once
        {
            std::putchar(mark); // get rid of spin character
            backspace();
            std::fflush(stdout);
            place = 0;
        }
        if (art)
        {
            art_open(art, tell); // do not screw up the pager
            art = ArticleNum{};
        }
        this->mode = SPIN_OFF;
        mark = ' ';
        break;
    }
}

// modulus for the spin...
void ProgressDisplay::spin(int count)
{
    if (!level)
    {
        return;
    }
    switch (mode)
    {
    case SPIN_BACKGROUND:
        if (!g_bkgnd_spinner)
        {
            return;
        }
        if (!(++this->count % count))
        {
            std::putchar(chars[++place % chars.size()]);
            backspace();
            std::fflush(stdout);
        }
        break;

    case SPIN_FOREGROUND:
        if (!(++this->count % count))
        {
            std::putchar('.');
            std::fflush(stdout);
        }
        break;

    case SPIN_BAR_GRAPH:
    {
        if (todo == 0)
        {
            break; // bail out rather than crash
        }
        int new_pos = (int) ((long) marks * ++this->count / todo);
        if (pos < new_pos && this->count <= todo + 1)
        {
            do
            {
                std::putchar('*');
            } while (++pos < new_pos);
            place = 0;
            std::fflush(stdout);
        }
        else if (!(this->count % count))
        {
            std::putchar(chars[++place % chars.size()]);
            backspace();
            std::fflush(stdout);
        }
        break;
    }
    }
}

bool ProgressDisplay::in_background()
{
    return mode == SPIN_BACKGROUND;
}
