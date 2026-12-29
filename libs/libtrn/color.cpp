/* color.cpp -  Color handling for trn 4.0.
 */
/* This software is copyrighted as detailed in the LICENSE file, and
 * this file is also Copyright 1995 by Gran Larsson <hoh@approve.se>. */
// Copyright (c) 2026, Richard Thomson

//
// The color handling is implemented as an attribute stack containing
// foreground color, background color, and video attribute for an object.
// Objects are screen features like "thread tree", "header lines",
// "subject line", and "command prompt". The intended use is something
// like this:
//
//      g_color.object(COLOR_HEADER, 1);
//      fputs(header_string, stdout);
//      g_color.pop();
//
// The g_color.pop function will take care of restoring all colors and
// attribute to the state before the g_color.object function was called.
//
// Colors and attributes are parsed from the [attribute] section
// in the trnrc file. Escape sequences for the colors are picked up
// from the terminal color registry by calling g_tc_colors.capability.
//
// If colors were specified in the [attribute] section, then colors
// are used, otherwise only normal monochrome video attributes.
//

#include <trn/color.h>

#include <config/common.h>
#include <config/string_case_compare.h>
#include <trn/final.h>
#include <trn/terminal.h>

#include <fmt/format.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>
#include <string_view>


//
// Object properties.
//
// Give default attributes that are used if the trnrc file has no,
// or just a few, lines in the [attribute] section.
//

ColorOutputContext g_color =
// clang-format off
{
    false,
    {
        { "default",          {}, {}, NO_MARKING   },
        { "ngname",           {}, {}, STANDOUT     },
        { "plus",             {}, {}, LAST_MARKING },
        { "minus",            {}, {}, LAST_MARKING },
        { "star",             {}, {}, LAST_MARKING },
        { "header",           {}, {}, LAST_MARKING },
        { "subject",          {}, {}, UNDERLINE    },
        { "tree",             {}, {}, LAST_MARKING },
        { "tree marker",      {}, {}, STANDOUT     },
        { "more",             {}, {}, STANDOUT     },
        { "heading",          {}, {}, STANDOUT     },
        { "command",          {}, {}, STANDOUT     },
        { "mouse bar",        {}, {}, STANDOUT     },
        { "notice",           {}, {}, STANDOUT     },
        { "score",            {}, {}, STANDOUT     },
        { "art heading",      {}, {}, LAST_MARKING },
        { "mime separator",   {}, {}, STANDOUT     },
        { "mime description", {}, {}, UNDERLINE    },
        { "cited text",       {}, {}, LAST_MARKING },
        { "body text",        {}, {}, NO_MARKING   },
    }
};
// clang-format on
