/* charsubst.cpp
 * vi: set sw=4 ts=8 ai sm noet :
 */
// Copyright (c) 2026, Richard Thomson
/*
 * Permission is hereby granted to copy, reproduce, redistribute or otherwise
 * use this software as long as: there is no monetary profit gained
 * specifically from the use or reproduction of this software, it is not
 * sold, rented, traded or otherwise marketed, and this copyright notice is
 * included prominently in any copy made.
 *
 * The authors make no claims as to the fitness or correctness of this software
 * for any use whatsoever, and it is provided as is. Any use of this software
 * is at the user's own risk.
 */

#include <trn/charsubst.h>

#include <config/config2.h>
#include <trn/IniSection.h>
#include <trn/trn.h>
#include <trn/utf.h>

#include <algorithm>
#include <charconv>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>

SubstitutionSettings g_subst;

namespace
{
constexpr std::string::size_type NO_CHAR_SUBST = std::string::npos;

} // namespace

void SubstitutionSettings::normalize_mode()
{
    if (charsets.empty())
    {
        index = NO_CHAR_SUBST;
    }
    else if (index != NO_CHAR_SUBST && index >= charsets.size())
    {
        index = 0;
    }
}

char SubstitutionSettings::current_mode()
{
    normalize_mode();
    return index == NO_CHAR_SUBST ? '\0' : charsets[index];
}

void SubstitutionSettings::set_mode(char mode)
{
    if (mode == '\0' || charsets.empty())
    {
        index = NO_CHAR_SUBST;
        return;
    }

    const std::string::size_type mode_pos = charsets.find(mode);
    if (mode_pos == std::string::npos)
    {
        reset_mode();
        return;
    }

    index = mode_pos;
}

void SubstitutionSettings::reset_mode()
{
    index = charsets.empty() ? NO_CHAR_SUBST : 0;
}

void SubstitutionSettings::next_mode()
{
    normalize_mode();
    if (index == NO_CHAR_SUBST)
    {
        reset_mode();
        return;
    }
    ++index;
    if (index >= charsets.size())
    {
        reset_mode();
    }
}

std::string SubstitutionSettings::current_char_subst()
{
    std::string_view show;

    switch (current_mode())
    {
    case 'm':
        show = g_verbose ? "[ISO->USmono] " : "[M] ";
        break;

    case 'a':
        show = g_verbose ? "[ISO->US] " : "[U] ";
        break;

    case 't':
        show = g_verbose ? "[TeX->ISO] " : "[T] ";
        break;

    case 'u':
        show = g_verbose ? "[Unicode->ASCII] " : "[A] ";
        break;

    default:
        show = "";
        break;
    }
    return std::string{show};
}


std::string SubstitutionSettings::subst(std::string_view input, char_int subst)
{
    const std::size_t newline = input.find('\n');
    if (newline != std::string_view::npos)
    {
        input = input.substr(0, newline + 1);
    }
    CharSubstitution substitution{subst, unicode_substitutions};
    std::string      result = substitution.substitute(input);
    result += substitution.finish();
    return result;
}
