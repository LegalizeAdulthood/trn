/* TermCapColors.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/TermCapColors.h>

#include <config/config.h>
#include <trn/final.h>

#include <fmt/format.h>

#include <cstdio>

#ifdef HAS_TERMLIB

// Parse a line from the [termcap] section of trnrc.
void TermCapColors::add_string(std::string_view capability, std::string_view value)
{
    int i;

    for (i = 0; i < string_cnt; i++)
    {
        if (strings[i].capability == capability)
        {
            break;
        }
    }
    if (i == string_cnt)
    {
        if (string_cnt == TC_STRINGS)
        {
            fmt::print(stderr, "trn: too many colors in [termcap] section (max is {}).\n",
                       static_cast<int>(TC_STRINGS));
            finalize(1);
        }
        string_cnt++;
        strings[i].capability = capability;
    }

    strings[i].string = value;
}

// Return the named termcap color capability's string.
std::string_view TermCapColors::capability(std::string_view capability)
{
    for (int c = 0; c < string_cnt; c++)
    {
        if (strings[c].capability == capability)
        {
            return strings[c].string;
        }
    }
    return {};
}

#endif // HAS_TERMLIB
