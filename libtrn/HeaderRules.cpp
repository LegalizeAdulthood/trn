/* HeaderRules.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/HeaderRules.h>

#include <config/string_case_compare.h>

#include <cctype>

static std::string lower_header_name(std::string_view header_name)
{
    std::string result;
    result.reserve(header_name.size());
    for (char ch : header_name)
    {
        const unsigned char uch = static_cast<unsigned char>(ch);
        result += std::isupper(uch) ? static_cast<char>(std::tolower(uch)) : ch;
    }
    return result;
}

void HeaderRules::init()
{
    for (int i = HEAD_FIRST + 1; i < HEAD_LAST; i++)
    {
        type_idx[type[i].name[0] - 'a'] = static_cast<HeaderLineType>(i);
    }

    user_type_max = 10;
    user_type.resize(user_type_max);
    user_type[user_type_count++].name = "*";
}

void HeaderRules::clear()
{
    user_type.clear();
    user_type.shrink_to_fit();
    user_type_count = 0;
}

void HeaderRules::reset_user_types()
{
    while (user_type_count > 1)
    {
        user_type[--user_type_count].name.clear();
    }
    user_type_index.fill(0);
}

HeaderLineType HeaderRules::set_line_type(std::string_view header_name)
{
    for (char ch : header_name)
    {
        // guard against space before :
        if (std::isspace(static_cast<unsigned char>(ch)))
        {
            return SOME_LINE;
        }
    }
    const std::size_t len = header_name.size();

    // now scan the HeaderType table, backwards so we don't have to supply an
    // extra terminating value, using first letter as index, and length as
    // optimization to avoid calling subroutine strEQ unnecessarily.  Hauls.
    //
    if (!header_name.empty())
    {
        const unsigned char first_char = static_cast<unsigned char>(header_name[0]);
        const char first = std::isupper(first_char) ? static_cast<char>(std::tolower(first_char)) : header_name[0];
        if (first >= 'a' && first <= 'z')
        {
            for (int i = type_idx[first - 'a']; type[i].name[0] == first; i--)
            {
                if (len == static_cast<std::size_t>(type[i].length) && string_case_equal(header_name, type[i].name))
                {
                    return static_cast<HeaderLineType>(i);
                }
            }
            if (len == static_cast<std::size_t>(type[CUSTOM_LINE].length) &&
                string_case_equal(header_name, type[CUSTOM_LINE].name))
            {
                return CUSTOM_LINE;
            }
            for (int i = user_type_index[first - 'a']; user_type[i].name[0] == first; i--)
            {
                const std::size_t user_len = static_cast<std::size_t>(user_type[i].length);
                if (len >= user_len //
                    && string_case_equal(header_name.substr(0, user_len), user_type[i].name))
                {
                    if (user_type[i].flags & HT_HIDE)
                    {
                        return HIDDEN_LINE;
                    }
                    return SHOWN_LINE;
                }
            }
        }
    }
    return SOME_LINE;
}

void HeaderRules::set_custom(std::string_view header_name, HeaderLineType fallback)
{
    type[CUSTOM_LINE].name = lower_header_name(header_name);
    type[CUSTOM_LINE].length = static_cast<char>(header_name.size());
    type[CUSTOM_LINE].flags = type[fallback].flags;
}
