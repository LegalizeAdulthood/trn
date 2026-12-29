/* rcln.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/rcln.h>

#include "rcln-internal.h"

#include <config/common.h>
#include <trn/datasrc.h>
#include <trn/ngdata.h>
#include <trn/rcstuff.h>
#include <trn/string-algos.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/util.h>
#include <util/util2.h>

#include <fmt/format.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>


bool g_to_read_quiet{};

void rcln_init()
{
}

// add an article number to a newsgroup, if it isn't already read

int add_art_num(DataSource *dp, ArticleNum art_num, std::string_view newsgroup_name)
{
    ArticleNum min{};
    ArticleNum max{-1};
    ArticleNum lastnum{};

    if (!art_num)
    {
        return 0;
    }
    NewsgroupData *np = find_newsgroup(newsgroup_name);
    if (np == nullptr)                  // not found in newsrc?
    {
        return 0;
    }
    if (!np->uses_source(dp)) // punt on cross-host xrefs
    {
#ifdef DEBUG
        if (g_debug & DEB_XREF_MARKER)
        {
            const std::string group_name{newsgroup_name};
            fmt::print("Cross-host xref to group {} ignored.\n", group_name);
        }
#endif
        return 0;
    }
    if (!np->m_num_offset)
    {
        return 0;
    }
#ifndef ANCIENT_NEWS
    if (!np->m_abs_first)
    {
        // Trim down the list due to expires if we haven't done so yet.
        np->set_to_read(ST_LAX);
    }
#endif

    if (np->m_to_read == TR_BOGUS)
    {
        return 0;
    }
    if (art_num > np->m_ng_max)
    {
        if (np->m_to_read > TR_NONE)
        {
            np->m_to_read += (ArticleUnread)(art_num - np->m_ng_max).value_of();
        }
        np->m_ng_max = art_num;
    }
#ifdef DEBUG
    if (g_debug & DEB_XREF_MARKER)
    {
        fmt::print("{}->\n{}{}{}\n", art_num.value_of(), np->rc_line(), np->m_subscribe_char, np->rc_numbers());
    }
#endif
    std::string_view rc_line = np->m_rc_line;
    const auto       is_digit_at = [rc_line](std::size_t offset)
    { return offset < rc_line.size() && std::isdigit(static_cast<unsigned char>(rc_line[offset])); };
    const auto digits_end = [rc_line](std::size_t offset)
    {
        const std::size_t end = rc_line.find_first_not_of("0123456789", offset);
        return end == std::string_view::npos ? rc_line.size() : end;
    };
    const auto next_digit = [rc_line](std::size_t offset)
    {
        const std::size_t next = rc_line.find_first_of("0123456789", offset);
        return next == std::string_view::npos ? rc_line.size() : next;
    };
    const auto parse_article_num = [rc_line](std::size_t offset)
    {
        long                   value{};
        const std::string_view text = rc_line.substr(offset);
        std::from_chars(text.data(), text.data() + text.size(), value);
        return ArticleNum{value};
    };

    const std::size_t numbers_offset = static_cast<std::size_t>(np->m_num_offset);
    std::size_t       s_offset = rc_line.find_first_not_of(' ', numbers_offset);
    if (s_offset == std::string_view::npos)
    {
        s_offset = rc_line.size();
    }
    std::size_t t_offset = s_offset;
    std::size_t max_offset = std::string_view::npos;
    while (is_digit_at(s_offset) && art_num >= (min = parse_article_num(s_offset)))
    {
        // while it might have been read
        t_offset = digits_end(s_offset);                           // skip number
        if (t_offset < rc_line.size() && rc_line[t_offset] == '-') // is it a range?
        {
            ++t_offset; // skip to next number
            if (art_num <= (max = parse_article_num(t_offset)))
            {
                return 0; // it is in range => already read
            }
            lastnum = max;                   // remember it
            max_offset = t_offset;           // remember position in case we
                                             // want to overwrite the max
            t_offset = digits_end(t_offset); // skip second number
        }
        else
        {
            if (art_num == min) // explicitly a read article?
            {
                return 0;
            }
            lastnum = min;                       // remember what the number was
            max_offset = std::string_view::npos; // last one was not a range
        }
        t_offset = next_digit(t_offset); // skip comma and any spaces
        s_offset = t_offset;
    }

    // we have not read it, so insert the article number before s

    const bool morenum = is_digit_at(s_offset); // will it need a comma after?
    np->show_subscribe_char();
    std::string new_rc_line;
    new_rc_line.reserve(rc_line.size() + MAX_DIGITS + 2);
    new_rc_line = np->m_rc_line; // make new rc line
    std::size_t write_offset{};
    std::string insert_text;
    // Can we just extend last range?
    if (max_offset != std::string_view::npos && lastnum && art_num == article_after(lastnum))
    {
        // then overwrite previous max
        write_offset = max_offset;
    }
    else
    {
        // point t into new line instead
        write_offset = t_offset;
        if (lastnum) // have we parsed any line?
        {
            if (!morenum) // are we adding to the tail?
            {
                insert_text = ","; // supply comma before
            }
            if (max_offset == std::string_view::npos && art_num == article_after(lastnum)) // adjacent singletons?
            {
                if (morenum && write_offset > 0 && new_rc_line[write_offset - 1] == ',')
                {
                    new_rc_line[write_offset - 1] = '-';
                }
                else if (!morenum)
                {
                    insert_text = "-";
                }
            }
        }
    }
    if (morenum) // is there more to life?
    {
        if (min == article_after(art_num)) // can we consolidate further?
        {
            bool        range_before = (write_offset > 0 && new_rc_line[write_offset - 1] == '-');
            std::size_t nextmax = digits_end(s_offset);
            bool        range_after = (nextmax < rc_line.size() && rc_line[nextmax] == '-');

            if (!range_before)
            {
                insert_text += fmt::format("{}-", art_num.value_of());
                // artnum will be new min
            }

            if (range_after)
            {
                s_offset = nextmax + 1; // current range min is redundant
            }
        }
        else
        {
            insert_text += fmt::format("{},", art_num.value_of());
            // put the number and comma
        }
    }
    else
    {
        insert_text += fmt::format("{}", art_num.value_of());
        // put the number there (wherever)
    }
    new_rc_line.erase(write_offset);
    new_rc_line += insert_text;
    new_rc_line += rc_line.substr(s_offset); // copy remainder of line
#ifdef DEBUG
    if (g_debug & DEB_XREF_MARKER)
    {
        fmt::print("{}\n", new_rc_line);
    }
#endif
    np->m_rc_line = std::move(new_rc_line);
    // pull the switcheroo
    np->hide_subscribe_char();
    // wipe out : or !
    if (np->m_to_read > TR_NONE)   // lest we turn unsub into bogus
    {
        np->m_to_read--;
    }
    return 0;
}

// delete an article number from a newsgroup, if it is there

#ifdef MARK_XREFS_UNREAD
void sub_art_num(DataSource *dp, ArticleNum art_num, std::string_view newsgroup_name)
{
    if (!art_num)
    {
        return;
    }
    NewsgroupData *np = find_newsgroup(newsgroup_name);
    if (np == nullptr) // not found in newsrc?
    {
        return;
    }
    if (!np->uses_source(dp)) // punt on cross-host xrefs
    {
        return;
    }
    if (!np->m_num_offset)
    {
        return;
    }
#ifdef DEBUG
    if (g_debug & DEB_XREF_MARKER)
    {
        fmt::print("{}<-\n{}{}{}\n", art_num.value_of(), np->rc_line(), np->m_subscribe_char, np->rc_numbers());
    }
#endif
    np->show_subscribe_char();
    std::string_view rc_line = np->m_rc_line;
    const auto       is_digit_at = [rc_line](std::size_t offset)
    { return offset < rc_line.size() && std::isdigit(static_cast<unsigned char>(rc_line[offset])); };
    const auto digits_end = [rc_line](std::size_t offset)
    {
        const std::size_t end = rc_line.find_first_not_of("0123456789", offset);
        return end == std::string_view::npos ? rc_line.size() : end;
    };
    const auto next_digit = [rc_line](std::size_t offset)
    {
        const std::size_t next = rc_line.find_first_of("0123456789", offset);
        return next == std::string_view::npos ? rc_line.size() : next;
    };
    const auto parse_article_num = [rc_line](std::size_t offset)
    {
        long                   value{};
        const std::string_view text = rc_line.substr(offset);
        std::from_chars(text.data(), text.data() + text.size(), value);
        return ArticleNum{value};
    };

    const std::size_t numbers_offset = static_cast<std::size_t>(np->m_num_offset);
    std::size_t       s_offset = rc_line.find_first_not_of(' ', numbers_offset);
    if (s_offset == std::string_view::npos)
    {
        s_offset = rc_line.size();
    }

    // a little optimization, since it is almost always the last number

    std::size_t t_offset = rc_line.size(); // find end of string
    std::size_t last_number = t_offset;
    while (last_number != s_offset && std::isdigit(static_cast<unsigned char>(rc_line[last_number - 1])))
    {
        --last_number;
    }
    if (last_number != s_offset && rc_line[last_number - 1] == ',' && parse_article_num(last_number) == art_num)
    {
        std::string new_rc_line;
        new_rc_line.reserve(rc_line.size());
        new_rc_line = rc_line.substr(0, last_number - 1);
#ifdef DEBUG
        if (g_debug & DEB_XREF_MARKER)
        {
            fmt::print("{}\n", new_rc_line);
        }
#endif
        np->m_rc_line = std::move(new_rc_line);
        np->hide_subscribe_char();
        if (np->m_to_read >= TR_NONE)
        {
            ++np->m_to_read;
        }
        return;
    }

    // not the last number, oh well, we may need the length anyway

    ArticleNum min{};
    while (is_digit_at(s_offset) && art_num >= (min = parse_article_num(s_offset)))
    {
        // while it might have been read
        t_offset = digits_end(s_offset);                           // skip number
        if (t_offset < rc_line.size() && rc_line[t_offset] == '-') // is it a range?
        {
            ++t_offset; // skip to next number
            ArticleNum max = parse_article_num(t_offset);
            t_offset = digits_end(t_offset); // skip second number
            if (art_num <= max)
            {
                // it is in range => already read
                ArticleNum split_num = art_num;
                if (art_num == min)
                {
                    min = article_after(min);
                    split_num = ArticleNum{};
                }
                else if (art_num == max)
                {
                    max = article_before(max);
                    split_num = ArticleNum{};
                }

                std::string new_rc_line;
                new_rc_line.reserve(rc_line.size() + (split_num ? (MAX_DIGITS + 1) * 2 + 1 : 2));
                new_rc_line = rc_line.substr(0, s_offset);
                if (split_num) // split into two ranges?
                {
                    new_rc_line += fmt::format("{}-{},{}-{}", min.value_of(), article_before(split_num).value_of(),
                                               article_after(split_num).value_of(), max.value_of());
                }
                else if (min == max)
                {
                    new_rc_line += fmt::format("{}", min.value_of());
                }
                else // only one range
                {
                    new_rc_line += fmt::format("{}-{}", min.value_of(), max.value_of());
                }
                new_rc_line += rc_line.substr(t_offset); // copy remainder over
#ifdef DEBUG
                if (g_debug & DEB_XREF_MARKER)
                {
                    fmt::print("{}\n", new_rc_line);
                }
#endif
                np->m_rc_line = std::move(new_rc_line);
                np->hide_subscribe_char();
                if (np->m_to_read >= TR_NONE)
                {
                    ++np->m_to_read;
                }
                return;
            }
        }
        else if (art_num == min) // explicitly a read article?
        {
            std::size_t remove_start = s_offset;
            std::size_t remove_end = t_offset;
            if (remove_end < rc_line.size() && rc_line[remove_end] == ',') // pick a comma, any comma
            {
                ++remove_end;
            }
            else if (remove_start > 0 && rc_line[remove_start - 1] == ',')
            {
                --remove_start;
            }
            else if (remove_start >= 2 && rc_line[remove_start - 2] == ',') // (in case of space)
            {
                remove_start -= 2;
            }

            std::string new_rc_line;
            new_rc_line.reserve(rc_line.size());
            new_rc_line = rc_line.substr(0, remove_start);
            new_rc_line += rc_line.substr(remove_end);
#ifdef DEBUG
            if (g_debug & DEB_XREF_MARKER)
            {
                fmt::print("{}\n", new_rc_line);
            }
#endif
            np->m_rc_line = std::move(new_rc_line);
            np->hide_subscribe_char();
            if (np->m_to_read >= TR_NONE)
            {
                ++np->m_to_read;
            }
            return;
        }
        t_offset = next_digit(t_offset); // skip comma and any spaces
        s_offset = t_offset;
    }
    np->hide_subscribe_char();
}
#endif

// Returns true if article is marked as read or does not exist
// could use a better name
bool was_read_group(ArticleNum artnum, std::string_view ngnam)
{
    ArticleNum min{};

    if (!artnum)
    {
        return true;
    }
    NewsgroupData *np = find_newsgroup(ngnam);
    if (np == nullptr) // not found in newsrc?
    {
        return true;
    }
    if (!np->m_num_offset) // no numbers on line
    {
        return false;
    }

    if (np->m_to_read == TR_BOGUS)
    {
        return true;
    }
    if (artnum > np->m_ng_max)
    {
        return false; // probably doesn't exist, however
    }
    std::string_view numbers = skip_eq(np->rc_numbers(), ' ');
    const auto       is_digit = [](char ch) { return std::isdigit(static_cast<unsigned char>(ch)); };
    const auto       parse_article_num = [](std::string_view text)
    {
        long value{};
        std::from_chars(text.data(), text.data() + text.size(), value);
        return ArticleNum{value};
    };
    while (!numbers.empty() && is_digit(numbers.front()) && artnum >= (min = parse_article_num(numbers)))
    {
        // while it might have been read
        numbers = skip_digits(numbers);                 // skip number
        if (!numbers.empty() && numbers.front() == '-') // is it a range?
        {
            numbers.remove_prefix(1); // skip to next number
            if (artnum <= parse_article_num(numbers))
            {
                return true; // it is in range => already read
            }
            numbers = skip_digits(numbers); // skip second number
        }
        else
        {
            if (artnum == min) // explicitly a read article?
            {
                return true;
            }
        }
        const std::string_view::const_iterator next_digit = std::find_if(numbers.begin(), numbers.end(), is_digit);
        numbers.remove_prefix(static_cast<std::size_t>(next_digit - numbers.begin()));
    }

    // we have not read it, so return false
    return false;
}
