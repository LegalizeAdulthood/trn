/* AddGroup.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/AddGroup.h>

#include <config/common.h>
#include <trn/final.h>
#include <trn/ngstuff.h>
#include <trn/rcstuff.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/util.h>

#include <fmt/format.h>

#include <cctype>
#include <cstdio>

int AddGroup::add_group_perform(std::string_view cmdlst, int output_level)
{
    if (output_level == 1)
    {
        fmt::print("{} ", m_name);
        std::fflush(stdout);
    }

    g_status.perform_count++;
    for (; !cmdlst.empty(); cmdlst.remove_prefix(1))
    {
        const int ch = cmdlst.front();
        if (std::isspace(ch) || ch == ':')
        {
            continue;
        }
        if (ch == '+')
        {
            m_flags |= AGF_SEL;
            g_selected_count++;
        }
        else if (ch == '-')
        {
            m_flags &= ~AGF_SEL;
            g_selected_count--;
        }
        else
        {
            g_msg = fmt::format("Unknown command: {}", cmdlst);
            error_msg(g_msg);
            return -1;
        }
        if (output_level && g_verbose)
        {
            std::fflush(stdout);
        }
        if (g_one_command)
        {
            break;
        }
    }
    if (output_level && g_verbose)
    {
        newline();
    }
    if (g_int_count)
    {
        g_int_count = 0;
        return -1;
    }
    return 1;
}
