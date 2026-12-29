/* HeaderRules.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/HeaderRules.h>

#include <config/common.h>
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

std::string HeaderRules::hidden_list()
{
    std::string headers;
    headers.reserve(LINE_BUF_LEN);
    for (int i = 1; i < user_type_count; i++)
    {
        if (!headers.empty())
        {
            headers += ',';
        }
        if (!user_type[i].flags)
        {
            headers += '!';
        }
        headers += user_type[i].name;
    }
    return headers;
}

std::string HeaderRules::magic_list()
{
    std::string headers;
    headers.reserve(LINE_BUF_LEN);
    for (int i = HEAD_FIRST; i < HEAD_LAST; i++)
    {
        if (!(type[i].flags & HT_MAGIC) != !(type[i].flags & HT_DEF_MAGIC))
        {
            if (!headers.empty())
            {
                headers += ',';
            }
            if (type[i].flags & HT_DEF_MAGIC)
            {
                headers += '!';
            }
            headers += type[i].name;
        }
    }
    return headers;
}

void HeaderRules::set_list(HeaderTypeFlags flag, HeaderTypeFlags def_flag, std::string_view prefix_list)
{
    if (flag == HT_HIDE || flag == HT_DEF_HIDE)
    {
        reset_user_types();
    }

    for (int i = HEAD_FIRST; i < HEAD_LAST; i++)
    {
        type[i].flags = ((type[i].flags & def_flag) ? (type[i].flags | flag) : (type[i].flags & ~flag));
    }
    std::string_view remaining = prefix_list.empty() ? std::string_view{" "} : prefix_list;
    while (true)
    {
        const std::size_t comma = remaining.find(',');
        std::string_view  header = remaining.substr(0, comma);
        bool              set_flag;
        if (!header.empty() && header.front() == '!')
        {
            set_flag = false;
            header.remove_prefix(1);
        }
        else
        {
            set_flag = true;
        }
        set(header, flag, set_flag);
        if (comma == std::string_view::npos)
        {
            break;
        }
        remaining.remove_prefix(comma + 1);
    }
}

void HeaderRules::set(std::string_view s, HeaderTypeFlags flag, bool set_flag)
{
    const int len = static_cast<int>(s.size());
    for (int i = HEAD_FIRST; i < HEAD_LAST; i++)
    {
        if (!len || string_case_equal(s, std::string_view{type[i].name}.substr(0, s.size())))
        {
            if (set_flag && (flag != HT_MAGIC || (type[i].flags & HT_MAGIC_OK)))
            {
                type[i].flags |= flag;
            }
            else
            {
                type[i].flags &= ~flag;
            }
        }
    }
    if (flag == HT_HIDE && !s.empty() && isalpha(s.front()))
    {
        char ch = std::isupper(s.front()) ? std::tolower(s.front()) : s.front();
        int  add_at = 0;
        int  killed = 0;
        bool save_it = true;
        for (int i = user_type_index[ch - 'a']; user_type[i].name[0] == ch; i--)
        {
            if (len <= user_type[i].length //
                && string_case_equal(s, std::string_view{user_type[i].name}.substr(0, s.size())))
            {
                user_type[i].name.clear();
                killed = i;
            }
            else if (len > user_type[i].length //
                     &&
                     string_case_equal(s.substr(0, static_cast<std::size_t>(user_type[i].length)), user_type[i].name))
            {
                if (!add_at)
                {
                    if (user_type[i].flags == (set_flag ? flag : 0))
                    {
                        save_it = false;
                    }
                    add_at = i + 1;
                }
            }
        }
        if (save_it)
        {
            if (!killed || (add_at && !user_type[add_at].name.empty()))
            {
                if (user_type_count >= user_type_max)
                {
                    user_type_max += 10;
                    user_type.resize(user_type_max);
                }
                if (!add_at)
                {
                    add_at = user_type_index[ch - 'a'] + 1;
                    if (add_at == 1)
                    {
                        add_at = user_type_count;
                    }
                }
                for (int i = user_type_count; i > add_at; i--)
                {
                    user_type[i] = user_type[i - 1];
                }
                user_type_count++;
            }
            else if (!add_at)
            {
                add_at = killed;
            }
            user_type[add_at].length = len;
            user_type[add_at].flags = set_flag ? flag : 0;
            user_type[add_at].name = s;
            for (char &c : user_type[add_at].name)
            {
                if (std::isupper(c))
                {
                    c = static_cast<char>(std::tolower(c));
                }
            }
        }
        if (killed)
        {
            while (killed < user_type_count && !user_type[killed].name.empty())
            {
                killed++;
            }
            for (int i = killed + 1; i < user_type_count; i++)
            {
                if (!user_type[i].name.empty())
                {
                    user_type[killed++] = user_type[i];
                }
            }
            user_type_count = killed;
        }
        user_type_index.fill(0);
        for (int i = 1; i < user_type_count; i++)
        {
            user_type_index[user_type[i].name[0] - 'a'] = i;
        }
    }
}
