/* NntpArticleCache.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/NntpArticleCache.h>

#include <charconv>
#include <config/common.h>
#include <config/string_case_compare.h>
#include <cstdio>
#include <ctime>
#include <fmt/format.h>
#include <iterator>
#include <nntp/nntpclient.h>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <system_error>
#include <trn/artio.h>
#include <trn/cache.h>
#include <trn/datasrc.h>
#include <trn/final.h>
#include <trn/head.h>
#include <trn/init.h>
#include <trn/ngdata.h>
#include <trn/nntp.h>
#include <trn/rcstuff.h>
#include <trn/terminal.h>
#include <trn/trn.h>

static std::string read_art_file_chunk(int limit)
{
    if (limit <= 1)
    {
        return {};
    }

    std::string line(static_cast<std::size_t>(limit), '\0');
    if (std::fgets(line.data(), limit, g_art_input.fp) == nullptr)
    {
        return {};
    }
    const std::size_t terminator = line.find('\0');
    line.resize(terminator == std::string::npos ? line.size() : terminator);
    return line;
}

void NntpArticleCache::body(ArticleNum art_num)
{
    std::string artname = art_name(art_num, false); // Is it already in a tmp file?
    if (!artname.empty())
    {
        if (body_pos >= 0)
        {
            finish_body(FB_DISCARD);
        }
        g_art_input.fp = std::fopen(artname.c_str(), "rb");
        stat_t art_stat{};
        if (g_art_input.fp && fstat(fileno(g_art_input.fp), &art_stat) == 0)
        {
            body_end = ArticlePosition{art_stat.st_size};
        }
        return;
    }

    artname = art_name(art_num, true); // Allocate a tmp file
    if (!(g_art_input.fp = std::fopen(artname.c_str(), "w+b")))
    {
        fmt::print(stderr, "\nUnable to write temporary file: '{}'.\n", artname);
        finalize(1);
    }
#ifdef SET_ARTICLE_TEMP_FILE_PERMISSIONS
    chmod(artname.c_str(), 0600);
#endif
    if (g_nntp.command(
            fmt::format("{} {}", g_parsed_header.parsed_art == art_num ? "BODY" : "ARTICLE", art_num.value_of())) <= 0)
    {
        finalize(1);
    }
    switch (g_nntp.check())
    {
    case -2:
    case -1:
        finalize(1);

    case 0:
        std::fclose(g_art_input.fp);
        g_art_input.fp = nullptr;
        errno = ENOENT; // Simulate file-not-found
        return;
    }
    body_pos = ArticlePosition{};
    if (g_parsed_header.parsed_art == art_num)
    {
        std::fwrite(g_parsed_header.head_buf.data(), 1, g_parsed_header.head_buf.size(), g_art_input.fp);
        body_end = ftell_art();
        g_parsed_header.positions[PAST_HEADER].min_pos = body_end;
    }
    else
    {
        std::string line;
        line.reserve(NNTP_STRLEN);
        body_end = ArticlePosition{};
        ArticlePosition prev_pos{};
        while (copy_body(line, NNTP_STRLEN, body_end + ArticlePosition{1}) > 0)
        {
            if (!line.empty() && line[0] == '\n' && (body_end - prev_pos).value_of() < NNTP_STRLEN)
            {
                break;
            }
            prev_pos = body_end;
        }
    }
    fseek(g_art_input.fp, 0L, 0);
    g_nntp.link.flags &= ~NNTP_NEW_CMD_OK;
}

ArticlePosition NntpArticleCache::art_size()
{
    return body_pos < 0 ? body_end : ArticlePosition{-1};
}

int NntpArticleCache::copy_body(std::string &line, int limit, ArticlePosition pos)
{
    bool had_nl = true;
    line.reserve(static_cast<std::size_t>(limit));

    while (pos > body_end || !had_nl)
    {
        const NNTPGetsResult result = g_nntp.gets(line, limit);
        if (result == NGSR_ERROR)
        {
            line = ".";
        }
        if (had_nl)
        {
            if (g_nntp.at_list_end(line))
            {
                std::fseek(g_art_input.fp, (long) body_pos.value_of(), 0);
                body_pos = ArticlePosition{-1};
                return 0;
            }
            if (!line.empty() && line[0] == '.')
            {
                line.erase(0, 1);
            }
        }
        if (result == NGSR_FULL_LINE)
        {
            line += '\n';
        }
        std::fwrite(line.data(), 1, line.size(), g_art_input.fp);
        body_end = ftell_art();
        had_nl = result == NGSR_FULL_LINE;
    }
    return 1;
}

int NntpArticleCache::finish_body(FinishBodyMode bmode)
{
    std::string line;
    line.reserve(NNTP_STRLEN);
    if (body_pos < 0)
    {
        return 0;
    }
    if (bmode == FB_DISCARD)
    {
    }
    else if (bmode == FB_OUTPUT)
    {
        if (g_verbose)
        {
            fmt::print("Receiving the rest of the article...");
        }
        else
        {
            fmt::print("Receiving...");
        }
        std::fflush(stdout);
    }
    if (body_end != body_pos)
    {
        std::fseek(g_art_input.fp, body_end.value_of(), 0);
    }
    if (bmode != FB_BACKGROUND)
    {
        copy_body(line, NNTP_STRLEN, ArticlePosition{0x7fffffffL});
    }
    else
    {
        while (copy_body(line, NNTP_STRLEN, body_end + ArticlePosition{1}))
        {
            if (input_pending())
            {
                break;
            }
        }
        if (body_pos >= 0)
        {
            std::fseek(g_art_input.fp, body_pos.value_of(), 0);
        }
    }
    if (bmode == FB_OUTPUT)
    {
        erase_line(false); // erase the prompt
    }
    return 1;
}

int NntpArticleCache::seek_art(ArticlePosition pos)
{
    if (body_pos >= 0)
    {
        if (body_end < pos)
        {
            std::string line;
            line.reserve(NNTP_STRLEN);
            std::fseek(g_art_input.fp, body_end.value_of(), 0);
            copy_body(line, NNTP_STRLEN, pos);
            if (body_pos >= 0)
            {
                body_pos = pos;
            }
        }
        else
        {
            body_pos = pos;
        }
    }
    return std::fseek(g_art_input.fp, pos.value_of(), 0);
}

ArticlePosition NntpArticleCache::tell_art()
{
    return body_pos < 0 ? ftell_art() : body_pos;
}

std::string NntpArticleCache::read_art(int limit)
{
    if (limit <= 1)
    {
        return {};
    }

    if (body_pos >= 0)
    {
        if (body_pos == body_end)
        {
            std::string line;
            line.reserve(static_cast<std::size_t>(limit));
            if (copy_body(line, limit, body_pos + ArticlePosition{1}) <= 0)
            {
                return {};
            }
            if (body_end - body_pos < ArticlePosition{limit})
            {
                body_pos = body_end;
                return line;
            }
            std::fseek(g_art_input.fp, body_pos.value_of(), 0);
        }
        std::string line = read_art_file_chunk(limit);
        if (line.empty())
        {
            return {};
        }
        body_pos = ftell_art();
        if (body_pos == body_end)
        {
            std::fseek(g_art_input.fp, body_pos.value_of(), 0); // Prepare for coming write
        }
        return line;
    }
    return read_art_file_chunk(limit);
}

std::string NntpArticleCache::art_name(ArticleNum art_num, bool allocate)
{
    std::time_t lowage;

    if (!art_num)
    {
        for (int i = 0; i < MAX_NNTP_ARTICLES; i++)
        {
            art_nums[i] = ArticleNum{};
            art_ages[i] = 0;
        }
        return {};
    }

    std::time_t now = std::time(nullptr);

    int j = 0;
    lowage = now;
    for (int i = 0; i < MAX_NNTP_ARTICLES; i++)
    {
        if (art_nums[i] == art_num)
        {
            art_ages[i] = now;
            return nntp_tmp_name(i);
        }
        if (art_ages[i] <= lowage)
        {
            j = i;
            lowage = art_ages[j];
        }
    }

    if (allocate)
    {
        art_nums[j] = art_num;
        art_ages[j] = now;
        return nntp_tmp_name(j);
    }

    return {};
}
