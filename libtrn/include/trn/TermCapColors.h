/* trn/TermCapColors.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_TERM_CAP_COLORS_H
#define TRN_TERM_CAP_COLORS_H

#include <config/common.h>

#include <string>
#include <string_view>

#ifdef HAS_TERMLIB

enum
{
    TC_STRINGS = 48 // number of colors we can keep track of
};

struct ColorCapability
{
    std::string capability; // name of capability, e.g. "foreground red"
    std::string string;     // escape sequence, e.g. "\033[31m"
};

struct TermCapColors
{
    void             add_string(std::string_view capability, std::string_view value);
    std::string_view capability(std::string_view capability);

    int             string_cnt{};
    ColorCapability strings[TC_STRINGS];
};

#endif // HAS_TERMLIB

#endif
