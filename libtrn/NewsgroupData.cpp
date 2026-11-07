/* NewsgroupData.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/NewsgroupData.h>

#include <algorithm>
#include <charconv>
#include <config/common.h>
#include <config/env.h>
#include <config/fdio.h>
#include <config/string_case_compare.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fmt/format.h>
#include <string>
#include <string_view>
#include <system_error>
#include <trn/bits.h>
#include <trn/cache.h>
#include <trn/change_dir.h>
#include <trn/datasrc.h>
#include <trn/final.h>
#include <trn/head.h>
#include <trn/kfile.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/nntp.h>
#include <trn/rcln.h>
#include <trn/rcstuff.h>
#include <trn/rt-select.h>
#include <trn/rthread.h>
#include <trn/scanart.h>
#include <trn/score.h>
#include <trn/size_cast.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>
#include <utility>
#include <vector>

struct ActiveLineFields
{
    long high{};
    long low{1};
    char status{'y'};
};

static void skip_active_field_space(std::string_view &text)
{
    const std::size_t non_space = text.find_first_not_of(" \f\n\r\t\v");
    text.remove_prefix(non_space == std::string_view::npos ? text.size() : non_space);
}

static bool read_active_field_number(std::string_view &text, long &value)
{
    skip_active_field_space(text);
    const char                  *first = text.data();
    const char                  *last = first + text.size();
    long                         parsed{};
    const std::from_chars_result result = std::from_chars(first, last, parsed);
    if (result.ec != std::errc{})
    {
        return false;
    }
    value = parsed;
    text.remove_prefix(static_cast<std::size_t>(result.ptr - first));
    return true;
}

static ActiveLineFields parse_active_line_fields(std::string_view fields, bool has_low_field)
{
    ActiveLineFields result;
    if (!read_active_field_number(fields, result.high))
    {
        return result;
    }
    if (has_low_field && !read_active_field_number(fields, result.low))
    {
        return result;
    }
    skip_active_field_space(fields);
    if (!fields.empty())
    {
        result.status = fields.front();
    }
    return result;
}

std::string_view NewsgroupData::rc_line() const
{
    const std::string_view rc_line = m_rc_line;
    return rc_line.substr(0, rc_line.find('\0'));
}

std::string_view NewsgroupData::rc_numbers() const
{
    const std::string_view rc_line = m_rc_line;
    const std::size_t      offset = static_cast<std::size_t>(m_num_offset);
    return rc_line.substr(std::min(offset, rc_line.size()));
}

std::string_view NewsgroupData::rc_name() const
{
    return {m_rc_line.data(), static_cast<std::size_t>(m_num_offset ? m_num_offset - 1 : m_rc_line.size())};
}

void NewsgroupData::hide_subscribe_char()
{
    if (m_num_offset)
    {
        m_rc_line[m_num_offset - 1] = '\0';
    }
}

void NewsgroupData::show_subscribe_char()
{
    if (m_num_offset)
    {
        m_rc_line[m_num_offset - 1] = m_subscribe_char;
    }
}

bool NewsgroupData::uses_source(const DataSource *source) const
{
    return m_rc->data_source == source;
}

bool NewsgroupData::same_source(const NewsgroupData &other) const
{
    return uses_source(other.m_rc->data_source);
}

void NewsgroupData::mark_changed()
{
    m_rc->mark_changed();
}

void NewsgroupData::subscribe()
{
    m_subscribe_char = ':';
    mark_changed();
}

void NewsgroupData::unsubscribe()
{
    m_subscribe_char = UNSUBSCRIBED_CHAR;
    mark_changed();
}

void NewsgroupData::set_rc_line(std::string line, ArticleUnread unread)
{
    m_rc_line = std::move(line);
    hide_subscribe_char();
    if (m_subscribe_char == UNSUBSCRIBED_CHAR) // did they unsubscribe?
    {
        m_to_read = TR_UNSUB; // make line invisible
    }
    else
    {
        m_to_read = unread; // otherwise, remember the count
    }
    mark_changed();
}

bool NewsgroupData::has_full_active_list() const
{
    return m_rc->data_source->has_full_active_list();
}

// find the maximum article number of a newsgroup
//
ArticleNum NewsgroupData::get_newsgroup_size()
{
    long last;
    long first;
    char ch;

    const std::string_view group_name{rc_name()};
    int                    len = static_cast<int>(group_name.size());

    const std::string active_line = m_rc->data_source->find_active_group(group_name, m_ng_max);
    if (active_line.empty())
    {
        if (m_subscribe_char == ':')
        {
            unsubscribe();
            --g_newsgroup_to_read;
        }
        return ArticleNum{TR_BOGUS};
    }

    const std::string_view fields = std::string_view{active_line}.substr(static_cast<std::size_t>(len) + 1);
#ifdef ANCIENT_NEWS
    const ActiveLineFields active_fields = parse_active_line_fields(fields, false);
    first = 1;
#else
    const ActiveLineFields active_fields = parse_active_line_fields(fields, true);
    first = active_fields.low;
#endif
    last = active_fields.high;
    ch = active_fields.status;
    if (!m_abs_first)
    {
        m_abs_first = ArticleNum{first};
    }
    if (!g_in_ng)
    {
        if (g_redirected)
        {
            g_redirected = false;
            g_redirected_to.clear();
        }
        switch (ch)
        {
        case 'n':
            g_moderated = get_env_var("NOPOSTRING", " (no posting)");
            break;

        case 'm':
            g_moderated = get_env_var("MODSTRING", " (moderated)");
            break;

        case 'x':
            g_redirected = true;
            g_redirected_to.clear();
            g_moderated = " (DISABLED)";
            break;

        case '=':
        {
            std::string_view redirect = active_line;
            if (!redirect.empty() && redirect.back() == '\n')
            {
                redirect.remove_suffix(1);
            }
            g_redirected = true;
            g_redirected_to.assign(redirect.substr(redirect.rfind('=') + 1));
            g_moderated = " (REDIRECTED)";
            break;
        }

        default:
            g_moderated.clear();
            break;
        }
    }
    if (last <= m_ng_max.value_of())
    {
        return m_ng_max;
    }
    return m_ng_max = ArticleNum{last};
}
