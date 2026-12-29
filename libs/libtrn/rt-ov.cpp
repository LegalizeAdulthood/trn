/* rt-ov.cpp
*/
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/rt-ov.h>

#include <config/common.h>
#include <config/string_case_compare.h>
#include <nntp/nntpclient.h>
#include <parsedate/parsedate.h>
#include <trn/cache.h>
#include <trn/datasrc.h>
#include <trn/final.h>
#include <trn/head.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/nntp.h>
#include <trn/rt-util.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/util.h>
#include <util/env.h>

#include <fmt/format.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <string>
#include <string_view>

// How many overview lines to read with one NNTP call
enum
{
    OV_CHUNK_SIZE = 40
};

static HeaderLineType s_header_num[] = {
    PAST_HEADER, SUBJ_LINE, FROM_LINE, DATE_LINE, MSG_ID_LINE,
    REFS_LINE, BYTES_LINE, LINES_LINE, XREF_LINE
};

static void             ov_parse(std::string_view line, ArticleNum artnum, bool remote);
static std::string      ov_name(std::string_view group);
static OverviewFieldNum ov_num(std::string_view header_name);

bool ov_init()
{
    bool has_overview_fmt;
    OverviewFieldNum *fieldnum = g_data_source->m_field_num;
    FieldFlags  *fieldflags = g_data_source->m_field_flags;
    g_data_source->m_flags &= ~DF_TRY_OVERVIEW;
    std::ifstream overview;
    if (g_data_source->m_over_dir.empty())
    {
        if (nntp_overview({}) < 0)
        {
            return false;
        }
        // Just in case...
        if (!g_nntp.ser_line.empty() && g_nntp.ser_line.front() == NNTP_CLASS_OK)
        {
            nntp_finish_list();
        }
        int ret = nntp_overview_format();
        if (ret < -1)
        {
            return false;
        }
        has_overview_fmt = ret > 0;
    }
    else
    {
        if (!g_data_source->m_over_fmt.empty())
        {
            overview.open(g_data_source->m_over_fmt);
        }
        has_overview_fmt = overview.is_open();
    }

    if (has_overview_fmt)
    {
        int i;
        fieldnum[0] = OV_NUM;
        fieldflags[OV_NUM] = FF_HAS_FIELD;
        std::string overview_line;
        overview_line.reserve(NNTP_STRLEN);
        for (i = 1;;)
        {
            std::string_view line;
            if (g_data_source->m_over_dir.empty())
            {
                if (g_nntp.gets(overview_line, NNTP_STRLEN) == NGSR_ERROR)
                {
                    break;
                }
                if (g_nntp.at_list_end(overview_line))
                {
                    break;
                }
                line = overview_line;
            }
            else
            {
                if (!std::getline(overview, overview_line))
                {
                    break;
                }
                line = overview_line;
            }
            if (!line.empty() && line.front() == '#')
            {
                continue;
            }
            if (i < OV_MAX_FIELDS)
            {
                const std::size_t      colon = line.find(':');
                const OverviewFieldNum field = ov_num(line.substr(0, colon));
                fieldnum[i] = field;
                fieldflags[field] = FF_HAS_FIELD | ((colon != std::string_view::npos && line.size() - colon > 4 &&
                                                     string_case_equal(line.substr(colon + 1, 4), "full"))
                                                        ? FF_HAS_HDR
                                                        : FF_NONE);
                i++;
            }
        }
        if (!fieldflags[OV_SUBJ] || !fieldflags[OV_MSG_ID]
         || !fieldflags[OV_FROM] || !fieldflags[OV_DATE])
        {
            return false;
        }
        if (i < OV_MAX_FIELDS)
        {
            int j;
            for (j = OV_MAX_FIELDS; j--;)
            {
                if (!fieldflags[j])
                {
                    break;
                }
            }
            while (i < OV_MAX_FIELDS)
            {
                fieldnum[i++] = static_cast<OverviewFieldNum>(j);
            }
        }
    }
    else
    {
        for (int i = 0; i < OV_MAX_FIELDS; i++)
        {
            fieldnum[i] = static_cast<OverviewFieldNum>(i);
            fieldflags[i] = FF_HAS_FIELD;
        }
        fieldflags[OV_XREF] = FF_CHECK_FOR_FIELD | FF_CHECK_FOR_HEADER;
    }
    g_data_source->m_flags |= DF_TRY_OVERVIEW;
    return true;
}

OverviewFieldNum ov_num(std::string_view header_name)
{
    switch (g_header_rules.set_line_type(header_name))
    {
    case SUBJ_LINE:
        return OV_SUBJ;

    case AUTHOR_LINE:         // This hack is for the Baen NNTP server
    case FROM_LINE:
        return OV_FROM;

    case DATE_LINE:
        return OV_DATE;

    case MSG_ID_LINE:
        return OV_MSG_ID;

    case REFS_LINE:
        return OV_REFS;

    case BYTES_LINE:
        return OV_BYTES;

    case LINES_LINE:
        return OV_LINES;

    case XREF_LINE:
        return OV_XREF;
    }
    return OV_NUM;
}

// Process the data in the group's news-overview file.
bool ov_data(ArticleNum first, ArticleNum last, bool cheating)
{
    ArticleNum  artnum;
    ArticleNum  an;
    std::string line;
    bool success = true;
    ArticleNum  real_first = first;
    ArticleNum  real_last = last;
    int         line_cnt{};
    int         ov_chunk_size = cheating ? OV_CHUNK_SIZE : OV_CHUNK_SIZE * 8;
    std::time_t started_request;
    bool        remote = g_data_source->m_over_dir.empty();

beginning:
    line_cnt = 0;
    while (true)
    {
        artnum = g_cache.first(first);
        if (artnum > first || !(g_cache.ptr(artnum)->m_flags & AF_CACHED))
        {
            break;
        }
        g_progress.todo--;
        ++first;
    }
    if (first > last)
    {
        goto exit;
    }
    if (remote)
    {
        if ((last - first).value_of() > ov_chunk_size + ov_chunk_size / 2 - 1)
        {
            last = first + ArticleNum{ov_chunk_size - 1};
            line_cnt = 0;
        }
    }
    started_request = std::time(nullptr);
    while (true)
    {
        artnum = g_cache.last(last);
        if (artnum < last || !(g_cache.ptr(artnum)->m_flags & AF_CACHED))
        {
            break;
        }
        g_progress.todo--;
        --last;
    }

    if (remote)
    {
        if (nntp_overview(fmt::format("{}-{}", first.value_of(), last.value_of())) <= 0)
        {
            success = false;
            goto exit;
        }
        if (g_verbose && !g_subj.first && !g_data_source->m_ov_opened)
        {
            fmt::print("\nGetting overview file.");
            std::fflush(stdout);
        }
    }
    else if (g_data_source->m_ov_opened < started_request - 60 * 60)
    {
        ov_close();
        g_data_source->m_ov_in = std::fopen(ov_name(g_newsgroup_name).c_str(), "r");
        if (g_data_source->m_ov_in == nullptr)
        {
            return false;
        }
        if (g_verbose && !g_subj.first)
        {
            fmt::print("\nReading overview file.");
            std::fflush(stdout);
        }
    }
    if (!g_data_source->m_ov_opened)
    {
        if (cheating)
        {
            g_progress.set_spin(SPIN_BACKGROUND);
        }
        else
        {
            int lots2do = ((g_data_source->m_flags & DF_REMOTE)? g_net_speed : 20) * 100;
            g_progress.estimate = std::min(g_progress.estimate, g_progress.todo);
            g_progress.set_spin(g_progress.estimate > lots2do ? SPIN_BAR_GRAPH : SPIN_FOREGROUND);
        }
        g_data_source->m_ov_opened = started_request;
    }

    artnum = article_before(first);
    while (true)
    {
        if (remote)
        {
            const NntpListRowStatus status = g_nntp.read_list_row(line);
            if (status == NntpListRowStatus::TRANSPORT_FAILURE)
            {
                success = false;
                goto exit;
            }
            if (status == NntpListRowStatus::TERMINATOR)
            {
                break;
            }
            line_cnt++;
        }
        else if ((line = get_a_line(g_data_source->m_ov_in)).empty())
        {
            break;
        }

        std::string_view                       article_text{line};
        const std::string_view::const_iterator article_start =
            std::find_if_not(article_text.begin(), article_text.end(),
                             [](char ch) { return std::isspace(static_cast<unsigned char>(ch)); });
        article_text.remove_prefix(static_cast<std::size_t>(article_start - article_text.begin()));
        long article_number{};
        (void) std::from_chars(article_text.data(), article_text.data() + article_text.size(), article_number);
        an = ArticleNum{article_number};
        if (an < first)
        {
            continue;
        }
        if (an > last)
        {
            artnum = last;
            if (remote)
            {
                continue;
            }
            break;
        }
        g_progress.todo -= (an - artnum).value_of() - 1;
        ov_parse(line, artnum = an, remote);
        if (g_int_count)
        {
            g_int_count = 0;
            success = false;
            if (!remote)
            {
                break;
            }
        }
        if (!remote && cheating)
        {
            if (input_pending())
            {
                success = false;
                break;
            }
            if (g_nav.current.art != g_sentinel_art_ptr)
            {
                g_pushback.push('\f' | 0200);
                success = false;
                break;
            }
        }
    }
    if (remote && line_cnt == 0 && last < real_last)
    {
        an = nntp_find_real_art(last);
        if (an.value_of() > 0)
        {
            last = article_before(an);
            g_progress.todo -= (last - artnum).value_of();
            artnum = last;
        }
    }
    if (remote)
    {
        int cachemask = (g_threaded_group? AF_THREADED : AF_CACHED);
        for (Article *ap = g_cache.ptr(g_cache.first(real_first)); ap && ap->article_num() <= artnum;
             ap = g_cache.nextp(ap))
        {
            if (!(ap->m_flags & cachemask))
            {
                ap->one_missing();
            }
        }
        g_progress.todo -= (last - artnum).value_of();
    }
    if (artnum > g_cache.last_cached && artnum >= first)
    {
        g_cache.last_cached = artnum;
    }
exit:
    if (g_int_count || !success)
    {
        g_int_count = 0;
        success = false;
    }
    else if (remote)
    {
        if (cheating && g_nav.current.art != g_sentinel_art_ptr)
        {
            g_pushback.push('\f' | 0200);
            success = false;
        }
        else if (last < real_last)
        {
            if (!cheating || !input_pending())
            {
                long elapsed_time = std::time(nullptr) - started_request;
                long expected_time = cheating? 2 : 10;
                int max_chunk_size = cheating? 500 : 2000;
                ov_chunk_size += (expected_time - elapsed_time) * OV_CHUNK_SIZE;
                if (ov_chunk_size <= OV_CHUNK_SIZE / 2)
                {
                    ov_chunk_size = OV_CHUNK_SIZE / 2 + 1;
                }
                else if (ov_chunk_size > max_chunk_size)
                {
                    ov_chunk_size = max_chunk_size;
                }
                first = article_after(last);
                last = real_last;
                goto beginning;
            }
            success = false;
        }
    }
    if (!cheating && g_data_source->m_ov_in)
    {
        std::fseek(g_data_source->m_ov_in, 0L, 0); // rewind it for the cheating phase
    }
    if (success && real_first <= g_cache.first_cached)
    {
        g_cache.first_cached = real_first;
        g_cache.cached_all_in_range = true;
    }
    g_progress.set_spin(SPIN_POP);
    return success;
}

static void ov_parse(std::string_view line, ArticleNum artnum, bool remote)
{
    OverviewFieldNum *fieldnum = g_data_source->m_field_num;
    FieldFlags  *fieldflags = g_data_source->m_field_flags;
    std::array<std::string_view, OV_MAX_FIELDS> fields{};
    std::array<bool, OV_MAX_FIELDS>             field_present{};

    Article *article = g_cache.ptr(artnum);
    if (article->m_flags & AF_THREADED)
    {
        g_progress.todo--;
        return;
    }

    if (!line.empty() && line.back() == '\n')
    {
        line.remove_suffix(1);
        if (!line.empty() && line.back() == '\r')
        {
            line.remove_suffix(1);
        }
    }

    std::size_t field_start = 0;
    for (int i = 0; i < OV_MAX_FIELDS && field_start <= line.size();)
    {
        const std::size_t tab = line.find('\t', field_start);
        std::string_view  field =
            line.substr(field_start, tab == std::string_view::npos ? std::string_view::npos : tab - field_start);
        int fn = fieldnum[i];
        if (!(fieldflags[fn] & (FF_HAS_FIELD | FF_CHECK_FOR_FIELD)))
        {
            break;
        }
        if (fieldflags[fn] & (FF_HAS_HDR | FF_CHECK_FOR_HEADER))
        {
            const std::size_t colon = field.find(':');
            if (fieldflags[fn] & FF_CHECK_FOR_HEADER)
            {
                if (colon != std::string_view::npos)
                {
                    fieldflags[fn] |= FF_HAS_HDR;
                }
                fieldflags[fn] &= ~FF_CHECK_FOR_HEADER;
            }
            if (fieldflags[fn] & FF_HAS_HDR)
            {
                if (colon == std::string_view::npos)
                {
                    break;
                }
                const std::string_view header_name = field.substr(0, colon);
                if (string_case_compare(header_name, g_header_rules.type[s_header_num[fn]].name) != 0)
                {
                    if (tab == std::string_view::npos)
                    {
                        break;
                    }
                    field_start = tab + 1;
                    continue;
                }
                field.remove_prefix(colon + 1);
                while (!field.empty() && field.front() == ' ')
                {
                    field.remove_prefix(1);
                }
            }
        }
        fields[fn] = field;
        field_present[fn] = true;
        i++;
        if (tab == std::string_view::npos)
        {
            break;
        }
        field_start = tab + 1;
    }
    if (!field_present[OV_SUBJ] || !field_present[OV_MSG_ID]
     || !field_present[OV_FROM] || !field_present[OV_DATE])
    {
        return;         // skip this line if it's too short
    }

    if (!article->m_subj)
    {
        article->set_subj_line(fields[OV_SUBJ]);
    }
    if (!article->m_msg_id)
    {
        article->set_cached_line(MSG_ID_LINE, fields[OV_MSG_ID]);
    }
    if (!article->m_from)
    {
        article->set_cached_line(FROM_LINE, fields[OV_FROM]);
    }
    if (!article->m_date)
    {
        article->m_date = parsedate(std::string{fields[OV_DATE]}.c_str());
    }
    if (!article->m_bytes && field_present[OV_BYTES])
    {
        article->set_cached_line(BYTES_LINE, fields[OV_BYTES]);
    }
    if (!article->m_lines && field_present[OV_LINES])
    {
        article->set_cached_line(LINES_LINE, fields[OV_LINES]);
    }

    if (fieldflags[OV_XREF] & (FF_HAS_FIELD | FF_CHECK_FOR_FIELD))
    {
        if (!article->m_xrefs && field_present[OV_XREF])
        {
            // Exclude an xref for just this group
            const std::size_t colon = fields[OV_XREF].find(':');
            if (colon != std::string_view::npos && fields[OV_XREF].find(':', colon + 1) != std::string_view::npos)
            {
                article->m_xrefs = std::string{fields[OV_XREF]};
            }
        }

        if (fieldflags[OV_XREF] & FF_HAS_FIELD)
        {
            if (!article->m_xrefs)
            {
                article->m_xrefs = "";
            }
        }
        else if (field_present[OV_XREF])
        {
            for (ArticleNum an = g_cache.first(g_abs_first); an < artnum; an = g_cache.next(an))
            {
                Article *ap = g_cache.ptr(an);
                if (!ap->m_xrefs)
                {
                    ap->m_xrefs = "";
                }
            }
            fieldflags[OV_XREF] |= FF_HAS_FIELD;
        }
    }

    if (remote)
    {
        article->m_flags |= AF_EXISTS;
    }

    if (g_threaded_group)
    {
        if (article->valid_article())
        {
            article->thread_article(field_present[OV_REFS] ? fields[OV_REFS] : std::string_view{});
        }
    }
    else if (!(article->m_flags & AF_CACHED))
    {
        article->cache_article();
    }

    if (article->m_flags & AF_UNREAD)
    {
        article->check_poster();
    }
    g_progress.spin(100);
}

// Change a newsgroup name into the name of the overview data file.  We
// substitute any '.'s in the group name into '/'s, prepend the path, and
// append the '/.overview' or '.ov') on to the end.
//
static std::string ov_name(std::string_view group)
{
    std::string filename{g_data_source->m_over_dir};
    filename += '/';
    const std::string::size_type group_start = filename.size();
    filename += group;
    for (std::string::size_type i = group_start; i < filename.size(); ++i)
    {
        if (filename[i] == '.')
        {
            filename[i] = '/';
        }
    }
    filename += OV_FILE_NAME;
    return filename;
}

void ov_close()
{
    if (g_data_source && g_data_source->m_ov_opened)
    {
        if (g_data_source->m_ov_in)
        {
            (void) std::fclose(g_data_source->m_ov_in);
            g_data_source->m_ov_in = nullptr;
        }
        g_data_source->m_ov_opened = 0;
    }
}
