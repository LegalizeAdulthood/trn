/* NewsgroupData.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/NewsgroupData.h>

#include "rcstuff-internal.h"

#include <array>
#include <cstddef>
#include <filesystem>
#include <iterator>
#include <nntp/nntpclient.h>
#include <trn/autosub.h>
#include <trn/hash.h>
#include <trn/IniDocument.h>
#include <trn/IniSectionValues.h>
#include <trn/init.h>
#include <trn/last.h>
#include <trn/NewsrcCheckpoint.h>
#include <trn/only.h>
#include <trn/RcGroupConfig.h>
#include <trn/rt-page.h>
#include <trn/smisc.h>
#include <trn/univ.h>

#include <trn/addng.h>
#include <trn/CompiledRegex.h>
#include <trn/ngsrch.h>
#include <trn/ngstuff.h>
#include <trn/rt-util.h>

#include "rcln-internal.h"

#include <cctype>
#include <trn/string-algos.h>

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

void NewsgroupData::catch_up(int leave_count, int output_level)
{
    if (leave_count)
    {
        if (output_level)
        {
            if (g_verbose)
            {
                fmt::print("\nMarking all but {} articles in {} as read.\n", leave_count, rc_line());
            }
            else
            {
                fmt::print("\nAll but {} marked as read.\n", leave_count);
            }
        }
        check_expired(article_after(get_newsgroup_size() - ArticleNum{leave_count}));
        set_to_read(ST_STRICT);
    }
    else
    {
        if (output_level)
        {
            if (g_verbose)
            {
                fmt::print("\nMarking {} as all read.\n", rc_line());
            }
            else
            {
                fmt::print("\nMarked read\n");
            }
        }
        std::string line{rc_line()};
        line += ": 1-";
        line += std::to_string(get_newsgroup_size().value_of());
        m_rc_line = line;
        hide_subscribe_char();
        if (g_newsgroup_min_to_read > TR_NONE && m_to_read > TR_NONE)
        {
            --g_newsgroup_to_read;
        }
        m_to_read = TR_NONE;
    }
    mark_changed();
    if (!write_newsrcs(g_multirc))
    {
        get_anything();
    }
}

// calculate the number of unread articles for a newsgroup
//
void NewsgroupData::set_to_read(bool lax_high_check)
{
    bool       virgin_ng = (!m_abs_first);
    ArticleNum ngsize = get_newsgroup_size();
    ArticleNum unread = ngsize;
    ArticleNum newmax;

    if (ngsize.value_of() == TR_BOGUS)
    {
        if (!g_to_read_quiet)
        {
            fmt::print("\nInvalid (bogus) newsgroup found: {}\n", rc_line());
        }
        g_paranoid = true;
        if (virgin_ng || m_to_read >= g_newsgroup_min_to_read)
        {
            --g_newsgroup_to_read;
            g_missing_count++;
        }
        m_to_read = TR_BOGUS;
        return;
    }
    if (virgin_ng)
    {
        const std::string all_read = fmt::format(" 1-{}", ngsize.value_of());
        if (std::string_view{all_read} != rc_numbers())
        {
            check_expired(m_abs_first); // this might realloc rcline
        }
    }
    auto parse_article_num = [](std::string_view text)
    {
        const char *first = text.data();
        const char *last = first + text.size();
        while (first != last && std::isspace(static_cast<unsigned char>(*first)))
        {
            ++first;
        }
        long value{};
        std::from_chars(first, last, value);
        return ArticleNum{value};
    };
    const std::string_view nums = rc_numbers();
    std::string            ranges;
    ranges.reserve(std::max<std::size_t>(64, nums.size() + MAX_DIGITS + 1));
    ranges.append(nums.data(), nums.size());
    ranges += ',';
    std::string_view s = skip_space(ranges);
    for (std::size_t comma = s.find(','); comma != std::string_view::npos; comma = s.find(',')) // for each range
    {
        const std::string_view range = s.substr(0, comma);
        const std::size_t      hyphen = range.find('-');
        if (hyphen != std::string_view::npos) // find - in range, if any
        {
            newmax = parse_article_num(range.substr(hyphen + 1));
            unread -= newmax - parse_article_num(range);
        }
        else
        {
            newmax = parse_article_num(range);
        }
        if (newmax != 0)
        {
            --unread; // recalculate length
        }
        if (newmax > ngsize) // paranoia check
        {
            if (!lax_high_check && newmax > ngsize)
            {
                unread = ArticleNum{-1};
                break;
            }
            unread += newmax - ngsize;
            m_ng_max = newmax;
            ngsize = newmax;
        }
        s.remove_prefix(comma + 1);
    }
    if (unread < 0) // SOMEONE RESET THE NEWSGROUP!!!
    {
        unread = ngsize; // assume nothing carried over
        if (!g_to_read_quiet)
        {
            fmt::print("\nSomebody reset {} -- assuming nothing read.\n", rc_line());
        }
        const std::size_t numbers_offset = std::min(static_cast<std::size_t>(m_num_offset), m_rc_line.size());
        m_rc_line.erase(numbers_offset);
        g_paranoid = true; // enough to make a guy paranoid
        mark_changed();
    }
    if (m_subscribe_char == UNSUBSCRIBED_CHAR)
    {
        unread = ArticleNum{TR_UNSUB};
    }

    if (unread.value_of() >= g_newsgroup_min_to_read)
    {
        if (!virgin_ng && m_to_read < g_newsgroup_min_to_read)
        {
            ++g_newsgroup_to_read;
        }
    }
    else if (unread <= 0)
    {
        if (virgin_ng || m_to_read >= g_newsgroup_min_to_read)
        {
            --g_newsgroup_to_read;
            if (virgin_ng)
            {
                g_missing_count++;
            }
        }
    }
    m_to_read = (ArticleUnread) unread.value_of(); // remember how many are left
}

// make sure expired articles are marked as read
//
void NewsgroupData::check_expired(ArticleNum first)
{
    ArticleNum num;
    ArticleNum lastnum{};

    if (first <= 1)
    {
        return;
    }
#ifdef DEBUG
    if (g_debug & DEB_XREF_MARKER)
    {
        fmt::print("1-{}->\n{}{}{}\n", first.value_of() - 1, rc_line(), m_subscribe_char, rc_numbers());
    }
#endif
    std::string_view       line = m_rc_line;
    const std::size_t      numbers_offset = static_cast<std::size_t>(m_num_offset);
    const std::string_view numbers = line.substr(numbers_offset);
    const auto first_non_space = std::find_if_not(numbers.begin(), numbers.end(),
                                                  [](char ch) { return std::isspace(static_cast<unsigned char>(ch)); });
    const auto digits_end = [line](std::size_t offset)
    {
        const std::size_t end = line.find_first_not_of("0123456789", offset);
        return end == std::string_view::npos ? line.size() : end;
    };
    const auto next_digit = [line](std::size_t offset)
    {
        const std::size_t next = line.find_first_of("0123456789", offset);
        return next == std::string_view::npos ? line.size() : next;
    };
    const auto parse_article_num = [line](std::size_t offset)
    {
        long                   value{};
        const std::string_view text = line.substr(offset);
        std::from_chars(text.data(), text.data() + text.size(), value);
        return ArticleNum{value};
    };

    std::size_t s_offset = numbers_offset + static_cast<std::size_t>(first_non_space - numbers.begin());
    while (s_offset < line.size() && (num = parse_article_num(s_offset)) <= first)
    {
        s_offset = next_digit(digits_end(s_offset));
        lastnum = num;
    }

    const std::string_view prefix{line.data(), numbers_offset};
    const std::string_view remainder = line.substr(s_offset);
    if (!remainder.empty() && s_offset > 0 && line[s_offset - 1] == '-') // landed in a range?
    {
        if (lastnum != 1)
        {
            m_rc_line = fmt::format("{} 1-{}", prefix, remainder);
            mark_changed();
        }
    }
    else
    {
        // s now points to what should follow the first range
        m_rc_line = fmt::format("{} 1-{}{}{}", prefix, first.value_of() - (lastnum != first),
                                !remainder.empty() ? "," : "", remainder);
        mark_changed();
    }

#ifdef DEBUG
    if (g_debug & DEB_XREF_MARKER)
    {
        fmt::print("{}{}{}\n", rc_line(), m_subscribe_char, rc_numbers());
    }
#endif
}

bool NewsgroupData::newsgroup_wanted()
{
    return g_ng_search.matches(m_rc_line);
}

static bool relocation_command_needs_completion(std::string_view command)
{
    return command.size() > 1 && command[1] == FINISH_CMD;
}

static std::string finish_relocation_command(std::string_view command)
{
    if (!relocation_command_needs_completion(command))
    {
        return std::string{command};
    }
    return finish_command(command.substr(0, 1), true);
}

void NewsgroupData::abandon_newsgroup()
{
    std::string some_buf;

    // open newsrc backup copy and try to find the prior value for the group.
    std::FILE *rcfp = std::fopen(m_rc->old_name.string().c_str(), "r");
    if (rcfp != nullptr)
    {
        const std::string_view group_name = rc_name();
        const std::size_t      separator = group_name.size();

        while (!(some_buf = get_a_line(rcfp)).empty())
        {
            if (some_buf.back() == '\n')
            {
                some_buf.pop_back(); // wipe out newline
            }
            const std::string_view old_line{some_buf};
            if (old_line.size() > separator &&
                (old_line[separator] == ':' || old_line[separator] == UNSUBSCRIBED_CHAR) &&
                old_line.substr(0, separator) == group_name)
            {
                break;
            }
            some_buf.clear();
        }
        std::fclose(rcfp);
    }
    else if (errno != ENOENT)
    {
        fmt::print("Unable to open {}.\n", m_rc->old_name.generic_string());
        term_down(1);
        return;
    }
    if (some_buf.empty())
    {
        m_rc_line.resize(static_cast<std::size_t>(m_num_offset - 1));
        m_abs_first = ArticleNum{}; // force group to be re-calculated
    }
    else
    {
        m_rc_line = std::move(some_buf);
    }
    parse_rcline(this);
    if (m_subscribe_char == UNSUBSCRIBED_CHAR)
    {
        m_subscribe_char = ':';
    }
    mark_changed();
    set_to_read(ST_LAX);
}

bool NewsgroupData::relocate_newsgroup(NewsgroupNum newnum)
{
    const std::string_view dflt = (this != g_current_newsgroup ? "$^.Lq" : "$^Lq");
    SelectionSortMode      save_sort = g_sel.sort;

    if (g_sel.newsgroup_sort != SS_NATURAL)
    {
        if (newnum < 0)
        {
            // ask if they want to keep the current order
            const std::string command = read_newsrc_prompt_command(
                "Sort newsrc(s) using current sort order?", MM_DELETE_BOGUS_NEWSGROUPS_PROMPT, "yn"); // TODO: !'D'
            print_prompt_command(command);
            newline();
            if (command_char(command) == 'y')
            {
                g_sel.set_selector(SM_NEWSGROUP, SS_NATURAL);
            }
            else
            {
                g_sel.sort = SS_NATURAL;
                g_sel.direction = 1;
                g_ng_order.sort();
            }
        }
        else
        {
            g_sel.sort = SS_NATURAL;
            g_sel.direction = 1;
            g_ng_order.sort();
        }
    }

    g_start_here = nullptr; // Disable this optimization
    if (!g_ng_order.move(this, newsgroup_before(g_newsgroup_count)))
    {
        return false;
    }
    mark_changed();

    if (newnum < 0)
    {
reask_reloc:
        unflush_output(); // disable any ^O in effect
        if (g_verbose)
        {
            fmt::print("\nPut newsgroup where? [{}] ", dflt);
        }
        else
        {
            fmt::print("\nPut where? [{}] ", dflt);
        }
        std::fflush(stdout);
        term_down(1);
reinp_reloc:
        eat_typeahead();
        std::string command = get_cmd();
        char        command_char = command.empty() ? '\0' : command.front();
        if (errno || command_char == '\f') // if return from stop signal
        {
            goto reask_reloc; // give them a prompt again
        }
        g_s_default_cmd = false;
        g_univ_default_cmd = false;
        if (command_char == ' ' || command_char == '\n' || command_char == '\r')
        {
            g_s_default_cmd = true;
            g_univ_default_cmd = true;
            command.clear();
            command.push_back(dflt.empty() ? '\0' : dflt.front());
            command.push_back(FINISH_CMD);
            command_char = command.empty() ? '\0' : command.front();
        }
        print_prompt_command(command);
        if (command_char == 'h')
        {
            if (g_verbose)
            {
                fmt::print("\n"
                           "\n"
                           "Type ^ to put the newsgroup first (position 0).\n"
                           "Type $ to put the newsgroup last (position {}).\n",
                           g_newsgroup_count.value_of() - 1);
                fmt::print("Type . to put it before the current newsgroup.\n"
                           "Type -newsgroup name to put it before that newsgroup.\n"
                           "Type +newsgroup name to put it after that newsgroup.\n"
                           "Type a number between 0 and {} to put it at that position.\n",
                           g_newsgroup_count.value_of() - 1);
                fmt::print("Type L for a listing of newsgroups and their positions.\n"
                           "Type q to abort the current action.\n");
            }
            else
            {
                fmt::print("\n"
                           "\n"
                           "^ to put newsgroup first (pos 0).\n"
                           "$ to put last (pos {}).\n",
                           g_newsgroup_count.value_of() - 1);
                fmt::print(". to put before current newsgroup.\n"
                           "-newsgroup to put before newsgroup.\n"
                           "+newsgroup to put after.\n"
                           "number in 0-{} to put at that pos.\n"
                           "L for list of newsrc.\n"
                           "q to abort\n",
                           g_newsgroup_count.value_of() - 1);
            }
            term_down(10);
            goto reask_reloc;
        }
        else if (command_char == 'q')
        {
            return false;
        }
        else if (command_char == 'L')
        {
            newline();
            list_newsgroups();
            goto reask_reloc;
        }
        else if (std::isdigit(static_cast<unsigned char>(command_char)))
        {
            const std::string full_command = finish_relocation_command(command);
            if (full_command.empty()) // get rest of command
            {
                goto reinp_reloc;
            }
            long command_number{};
            (void) std::from_chars(full_command.data(), full_command.data() + full_command.size(), command_number);
            newnum = NewsgroupNum{command_number};
            newnum = std::max(newnum, NewsgroupNum{});
            if (newnum >= g_newsgroup_count)
            {
                newnum = newsgroup_before(g_newsgroup_count);
            }
        }
        else if (command_char == '^')
        {
            newline();
            newnum = NewsgroupNum{};
        }
        else if (command_char == '$')
        {
            newnum = newsgroup_before(g_newsgroup_count);
        }
        else if (command_char == '.')
        {
            newline();
            newnum = g_current_newsgroup->m_num;
        }
        else if (command_char == '-' || command_char == '+')
        {
            const std::string full_command = finish_relocation_command(command);
            if (full_command.empty()) // get rest of command
            {
                goto reinp_reloc;
            }
            std::string_view group_name{full_command};
            group_name.remove_prefix(1);
            NewsgroupData *np = find_newsgroup(group_name);
            if (np == nullptr)
            {
                fmt::print("Not found.");
                goto reask_reloc;
            }
            newnum = np->m_num;
            if (command_char == '+')
            {
                ++newnum;
            }
        }
        else
        {
            fmt::print("\nType h for help.\n");
            term_down(2);
            settle_down();
            goto reask_reloc;
        }
    }

    if (newnum < newsgroup_before(g_newsgroup_count))
    {
        if (!g_ng_order.move(this, newnum))
        {
            return false;
        }
    }
    if (g_sel.newsgroup_sort != SS_NATURAL)
    {
        g_sel.sort = g_sel.newsgroup_sort;
        g_ng_order.sort();
        g_sel.sort = save_sort;
    }
    return true;
}
