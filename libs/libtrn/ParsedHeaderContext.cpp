/* ParsedHeaderContext.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/ParsedHeaderContext.h>

#include <internal/head-internal.h>

#include <parsedate/parsedate.h>
#include <trn/artio.h>
#include <trn/cache.h>
#include <trn/head.h>
#include <trn/string-algos.h>
#include <trn/util.h>

#include <fmt/format.h>

#include <algorithm>
#include <cstdio>
#include <iostream>
#include <limits>

// Uses the custom rule configured in g_header_rules.
void ParsedHeaderContext::locate_custom()
{
    positions[CUSTOM_LINE].min_pos = ArticlePosition{-1};
    positions[CUSTOM_LINE].max_pos = ArticlePosition{};
    if (!head_buf.empty())
    {
        const std::string_view header_text{head_buf};
        for (std::size_t line_start{}; line_start < header_text.size();)
        {
            const std::size_t line_end = header_text.find('\n', line_start);
            if (line_end == std::string_view::npos || line_end == line_start)
            {
                break;
            }
            const std::string_view line = header_text.substr(line_start, line_end - line_start);
            const std::size_t      colon = line.find(':');
            const std::size_t      next_line_start = line_end + 1;
            if (colon == std::string_view::npos || g_header_rules.set_line_type(line.substr(0, colon)) != CUSTOM_LINE)
            {
                line_start = next_line_start;
                continue;
            }
            positions[CUSTOM_LINE].min_pos = ArticlePosition{static_cast<long>(line_start)};
            std::size_t header_end = next_line_start;
            while (header_end < header_text.size() && is_hor_space(header_text[header_end]))
            {
                const std::size_t continuation_end = header_text.find('\n', header_end);
                if (continuation_end == std::string_view::npos)
                {
                    header_end = header_text.size();
                    break;
                }
                header_end = continuation_end + 1;
            }
            positions[CUSTOM_LINE].max_pos = ArticlePosition{static_cast<long>(header_end)};
            break;
        }
    }
}

// restart_header may insert into the active g_cache.article_list.
void ParsedHeaderContext::start_header(ArticleNum artnum)
{
#ifdef DEBUG
    if (g_debug & DEB_HEADER)
    {
        dump_header("start_header\n");
    }
#endif
    for (HeaderPosition &i : positions)
    {
        i.min_pos = ArticlePosition{-1};
        i.max_pos = ArticlePosition{};
    }
    restart_header(artnum);
}

// g_cache.ptr looks up or creates an entry in the active g_cache.article_list.
void ParsedHeaderContext::restart_header(ArticleNum artnum)
{
    in_header = SOME_LINE;
    first_one = false;
    parsed_art = artnum;
    parsed_artp = g_cache.ptr(artnum);
}

void ParsedHeaderContext::end_line()
{
    if (first_one) // did we just pass 1st occurrence?
    {
        first_one = false;
        // remember where line left off
        positions[in_header].max_pos = g_art_input.pos;
        if (g_header_rules.type[in_header].flags & HT_CACHED)
        {
            if (parsed_artp->get_cached_line_view(in_header, true).empty())
            {
                int start = positions[in_header].min_pos.value_of() + g_header_rules.type[in_header].length + 1;
                while (is_hor_space(head_buf[start]))
                {
                    start++;
                }
                MemorySize size = g_art_input.pos.value_of() - start + 1 - 1; // pre-strip newline
                if (in_header == SUBJ_LINE)
                {
                    const std::size_t subj_size = size > 0 ? static_cast<std::size_t>(size - 1) : 0;
                    parsed_artp->set_subj_line(std::string_view{head_buf.data() + start, subj_size});
                }
                else
                {
                    const std::size_t line_size = size > 0 ? static_cast<std::size_t>(size - 1) : 0;
                    parsed_artp->set_cached_line(in_header, std::string_view{head_buf.data() + start, line_size});
                }
            }
        }
    }
}

bool ParsedHeaderContext::parse_line(std::string_view art_buf, int new_hide, int old_hide)
{
    if (!art_buf.empty() && is_hor_space(art_buf.front())) // continuation line?
    {
        return old_hide;
    }

    end_line();
    const std::size_t colon = art_buf.find(':');
    if (colon == std::string_view::npos) // is it the end of the header?
    {
        // Did NNTP ship us a mal-formed header line?
        if (reading_nntp_header && !art_buf.empty() && art_buf.front() != '\n')
        {
            in_header = SOME_LINE;
            return new_hide;
        }
        in_header = PAST_HEADER;
    }
    else // it is a new header line
    {
        in_header = g_header_rules.set_line_type(art_buf.substr(0, colon));
        first_one = (positions[in_header].min_pos < ArticlePosition{});
        if (first_one)
        {
            positions[in_header].min_pos = g_art_input.pos;
            if (in_header == DATE_LINE)
            {
                if (!parsed_artp->m_date)
                {
                    const std::size_t date_start = std::min<std::size_t>(6, art_buf.size());
                    const std::string date_text{art_buf.substr(date_start)};
                    parsed_artp->m_date = parsedate(date_text.c_str());
                }
            }
        }
#ifdef DEBUG
        if (g_debug & DEB_HEADER)
        {
            std::string header_text{art_buf};
            dump_header(header_text.data());
        }
#endif
        if (g_header_rules.type[in_header].flags & HT_HIDE)
        {
            return new_hide;
        }
    }
    return false; // don't hide this line
}

bool ParsedHeaderContext::line_span(HeaderLineType which_line, char *&line, int &size)
{
    ArticlePosition firstpos = positions[which_line].min_pos;
    if (firstpos < 0)
    {
        line = nullptr;
        size = 0;
        return false;
    }

    firstpos += ArticlePosition{g_header_rules.type[which_line].length + 1};
    ArticlePosition lastpos = positions[which_line].max_pos;
    size = (lastpos - firstpos).value_of();
    line = head_buf.data() + firstpos.value_of();
    while (is_hor_space(*line))
    {
        line++;
        size--;
    }
#ifdef DEBUG
    if (g_debug && (size < 1 || size > 1000))
    {
        fmt::print(stdout, "Firstpos = {}, lastpos = {}\n", firstpos.value_of(), lastpos.value_of());
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }
#endif
    return true;
}

std::string ParsedHeaderContext::current_line_text(HeaderLineType which_line)
{
    char *line;
    int   size;

    if (!line_span(which_line, line, size))
    {
        return {};
    }

    return header_line_text(std::string_view{line, static_cast<std::size_t>(std::max(size, 0))});
}
