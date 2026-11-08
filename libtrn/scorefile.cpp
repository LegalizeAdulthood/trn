/* scorefile.cpp
 *
 * A simple "proof of concept" scoring file for headers.
 * (yeah, right. :)
 */
// This file Copyright 1992, 1993 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/scorefile-internal.h>

#include "scorefile-private.h"

#include <config/common.h>
#include <config/env.h>
#include <config/string_case_compare.h>
#include <trn/cache.h>
#include <trn/CompiledRegex.h> // regex matches
#include <trn/head.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rt-util.h>
#include <trn/score.h>  // shared stuff...
#include <trn/size_cast.h>
#include <trn/string-algos.h>
#include <trn/terminal.h> // finish_command()
#include <trn/url.h>
#include <trn/util.h>
#include <util/env.h> // get_val
#include <util/util2.h>

#include <fmt/format.h>

#include <cctype>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

static std::string_view sf_get_extra_header(ArticleNum art, int hnum);

int  g_sf_score_verbose{}; // when true, the scoring routine prints lots of info...
bool g_sf_verbose{true};   // if true print more stuff while loading

ScoreRules g_score_rules;

ScoreRuleCompiler g_score_compiler;

ScoreFileCache                      g_score_cache{{}, sf_default_url_get};

static fs::path sf_get_filename(int level);
static std::string sf_missing_score(std::string_view line);
static std::string sf_get_line(ArticleNum a, HeaderLineType h);
static void  sf_print_match(int indx);

void sf_set_url_getter_for_test(ScoreFileUrlGetter *getter)
{
    g_score_cache.url_getter = getter != nullptr ? getter : sf_default_url_get;
}

void sf_clear_file_cache_for_test()
{
    g_score_cache.file_clear();
}

// Must be called before any other sf_ routine (once for each group)
void sf_init()
{
    g_score_rules.clear_lists();

    // initialize abbreviation list
    g_score_compiler.abbr = {};

    if (g_sf_verbose)
    {
        fmt::print("\nReading score files...\n");
    }
    g_score_compiler.file_level = 0;
    // find # of levels
    const std::string group_name = file_exp("%C");
    int               level = 0;
    for (char ch : group_name)
    {
        if (ch == '.')
        {
            level++; // count dots in group name
        }
    }
    level++;

    // the main read-in loop
    for (int i = 0; i <= level; i++)
    {
        const fs::path score_file = sf_get_filename(i);
        if (!score_file.empty())
        {
            g_score_compiler.do_file(score_file.generic_string());
        }
    }

    // do post-processing (set thresholds and detect extra header usage)
    g_score_rules.has_extra_headers = false;
    // set thresholds from the g_score_rules.entries
    g_score_rules.reply_active = false;
    g_score_rules.new_author_active = false;
    g_scoring.kill_thresh_active = false;
    for (int i = 0; i < g_score_rules.num_entries; i++)
    {
        if (g_score_rules.entries[i].head_type >= HEAD_LAST)
        {
            g_score_rules.has_extra_headers = true;
        }
        switch (g_score_rules.entries[i].head_type)
        {
        case SF_KILL_THRESHOLD:
            g_scoring.kill_thresh_active = true;
            g_scoring.kill_thresh = g_score_rules.entries[i].score;
            if (g_sf_verbose)
            {
                int j;
                // rethink?
                for (j = i + 1; j < g_score_rules.num_entries; j++)
                {
                    if (g_score_rules.entries[j].head_type == SF_KILL_THRESHOLD)
                    {
                        break;
                    }
                }
                if (j == g_score_rules.num_entries) // no later thresholds
                {
                    fmt::print("killthreshold {}\n", g_scoring.kill_thresh);
                }
            }
            break;

        case SF_NEW_AUTHOR:
            g_score_rules.new_author_active = true;
            g_score_rules.new_author = g_score_rules.entries[i].score;
            if (g_sf_verbose)
            {
                int j;
                // rethink?
                for (j = i + 1; j < g_score_rules.num_entries; j++)
                {
                    if (g_score_rules.entries[j].head_type == SF_NEW_AUTHOR)
                    {
                        break;
                    }
                }
                if (j == g_score_rules.num_entries) // no later newauthors
                {
                    fmt::print("New Author score: {}\n", g_score_rules.new_author);
                }
            }
            break;

        case SF_REPLY:
            g_score_rules.reply_active = true;
            g_score_rules.reply_score = g_score_rules.entries[i].score;
            if (g_sf_verbose)
            {
                int j;
                // rethink?
                for (j = i + 1; j < g_score_rules.num_entries; j++)
                {
                    if (g_score_rules.entries[j].head_type == SF_REPLY)
                    {
                        break;
                    }
                }
                if (j == g_score_rules.num_entries) // no later reply rules
                {
                    fmt::print("Reply score: {}\n", g_score_rules.reply_score);
                }
            }
            break;
        }
    }
}

void sf_clean()
{
    g_score_rules.free_patterns();
    g_score_compiler.abbr = {};
    g_score_rules.clear_lists();
}

//ART_NUM art;          // article number to check
// int hnum;             // header number: offset into g_score_rules.extra_headers
static std::string_view sf_get_extra_header(ArticleNum art, int hnum)
{
    parse_header(art); // fast if already parsed

    const std::string     &head = g_score_rules.extra_headers[hnum];
    const std::string_view header_text{g_parsed_header.head_buf};

    for (std::size_t line_start{}; line_start < header_text.size();)
    {
        const std::size_t line_end = header_text.find('\n', line_start);
        if (line_end == std::string_view::npos || line_end == line_start)
        {
            break;
        }
        const std::string_view line = header_text.substr(line_start, line_end - line_start);
        const std::size_t      colon = line.find(':');
        if (colon != std::string_view::npos && string_case_equal(line.substr(0, colon), head))
        {
            std::string_view text = line.substr(colon + 1);
            text = skip_hor_space(text);
            return text;
        }
        line_start = line_end + 1;
    }
    return {};
}

// filenames of type a/b/c/foo.bar.misc for group foo.bar.misc
static fs::path sf_get_filename(int level)
{
    const fs::path score_dir{file_exp(get_env_var("SCOREDIR", DEFAULT_SCOREDIR))};
    if (!level)
    {
        // allow environment variable later...
        return score_dir / "global";
    }

    std::string            group_name = file_exp("%C");
    std::string::size_type pos = 0;
    // maybe redo this logic later...
    while (level--)
    {
        if (pos == group_name.size()) // no more name to match
        {
            return {};
        }
        pos = group_name.find('.', pos);
        if (pos == std::string::npos)
        {
            pos = group_name.size();
        }
        if (pos < group_name.size() && level)
        {
            pos++;
        }
    }
    group_name.resize(pos); // cut end of score file
    return score_dir / group_name;
}

// given a string, if no slashes prepends SCOREDIR env. variable
std::string sf_cmd_fname(std::string_view s)
{
    if (s.find('/') != std::string_view::npos)
    {
        return std::string{s};
    }
    // no slashes in this filename
    return (fs::path{get_env_var("SCOREDIR", DEFAULT_SCOREDIR)} / std::string{s}).generic_string();
}

int sf_score(ArticleNum a)
{
    if (g_cache.is_unavailable(a))
    {
        return LOW_SCORE;        // unavailable arts get low negative score.
    }

    // if there are no score entries, then the answer is real easy and quick
    if (g_score_rules.num_entries == 0)
    {
        return 0;
    }
    bool old_untrim = g_untrim_cache;
    g_untrim_cache = true;
    g_scoring.scoring = true; // loop prevention
    int sum = 0;

    // parse the header now if there are extra headers
    // (This could save disk accesses.)
    if (g_score_rules.has_extra_headers)
    {
        parse_header(a);
    }

    for (int i = 0; i < g_score_rules.num_entries; i++)
    {
        const int head_type = g_score_rules.entries[i].head_type;
        if (head_type <= 0) // don't use command headers for scoring
        {
            continue;   // the outer for loop
        }
        const HeaderLineType h = static_cast<HeaderLineType>(head_type);
        // if this head_type has been done before, this entry
        // has already been done
        if (g_score_rules.entries[i].flags & 2) // rule has been applied
        {
            g_score_rules.entries[i].flags &= 0xfd; // turn off flag
            continue;                   // ...with the next rule
        }

        const std::string s = sf_get_line(a,h);
        if (s.empty())  // no such line for the article
        {
            continue; // with the g_score_rules.entries.
        }

        // do the matches for this header
        for (int j = i; j < g_score_rules.num_entries; j++)
        {
            // see if there is a match
            if (h == g_score_rules.entries[j].head_type)
            {
                if (j != i)             // set flag only for future rules
                {
                    g_score_rules.entries[j].flags |= 2; // rule has been applied.
                }
                if (g_score_rules.match(s, j))
                {
                    sum = sum + g_score_rules.entries[j].score;
                    if (h == FROM_LINE)
                    {
                        g_cache.ptr(a)->m_score_flags |= SFLAG_AUTHOR;
                    }
                    if (g_sf_score_verbose)
                    {
                        sf_print_match(j);
                    }
                }
            }
        }
    }
    if (g_score_rules.new_author_active && !(g_cache.ptr(a)->m_score_flags & SFLAG_AUTHOR))
    {
        sum = sum + g_score_rules.new_author; // add new author bonus
        if (g_sf_score_verbose)
        {
            fmt::print("New Author: {}\n", g_score_rules.new_author);
            // consider: print which file the bonus came from
        }
    }
    if (g_score_rules.reply_active)
    {
        // should be in cache if a rule above used the subject
        const std::string reply_subject = fetch_cache(a, SUBJ_LINE, true);
        // later: consider other possible reply forms (threading?)
        if (!reply_subject.empty())
        {
            if (subject_has_re(reply_subject))
            {
                sum = sum + g_score_rules.reply_score;
                if (g_sf_score_verbose)
                {
                    fmt::print("Reply: {}\n", g_score_rules.reply_score);
                    // consider: print which file the bonus came from
                }
            }
        }
    }
    g_untrim_cache = old_untrim;
    g_scoring.scoring = false;
    return sum;
}

// returns changed score line or empty if no changes
static std::string sf_missing_score(std::string_view line)
{
    // Keep an owned copy while finish_command reads new input.
    std::string saved_line{line};
    fmt::print("Possibly missing score.\n"
               "Type a score now or delete the colon to abort this entry:\n");
    const std::string command = finish_command(":", true); // print the CR
    if (command.empty())
    {
        return {}; // there was no score
    }
    std::string result = command.substr(1);
    result += ' ';
    result += saved_line;
    return result;
}

// Interprets the '\"' command for creating new score entries online
// consider using some external buffer rather than the 2 internal ones
void sf_append(std::string_view line)
{
    const std::size_t nul = line.find('\0');
    if (nul != std::string_view::npos)
    {
        line = line.substr(0, nul);
    }
    if (line.empty())
    {
        return; // do nothing with empty string
    }

    char filechar = line.front(); // ch is file abbreviation

    if (filechar == '?') // list known file abbreviations
    {
        fmt::print("List of abbreviation/file pairs\n");
        for (int i = 0; i < 256; i++)
        {
            if (!g_score_compiler.abbr[i].empty())
            {
                fmt::print("{} {}\n", static_cast<char>(i), g_score_compiler.abbr[i]);
            }
        }
        fmt::print("\" [The current newsgroup's score file]\n");
        fmt::print("* [The global score file]\n");
        return;
    }

    // skip whitespace after filechar
    std::string_view scoreline = line.substr(1);
    scoreline = skip_hor_space(scoreline);
    std::string missing_scoreline;

    const char ch = scoreline.empty() ? '\0' : scoreline.front(); // first non-whitespace after filechar
    // If the scorefile line does not begin with a number,
    // and is not a valid command, request a score
    if (!std::isdigit(static_cast<unsigned char>(ch)) && ch != '+' && ch != '-' && ch != ':' && ch != '!' && ch != '#')
    {
        if (!g_score_compiler.do_line(scoreline, true)) // just checking
        {
            missing_scoreline = sf_missing_score(scoreline);
            if (missing_scoreline.empty()) // no score typed
            {
                fmt::print("Score entry aborted.\n");
                return;
            }
            scoreline = missing_scoreline;
        }
    }

    // scoretext = first non-whitespace after score#
    std::string_view  scoretext = scoreline;
    const std::size_t scoretext_start = scoretext.find_first_not_of("0123456789+- \t");
    scoretext.remove_prefix(scoretext_start == std::string_view::npos ? scoretext.size() : scoretext_start);
    std::string shortcut_scoreline;

    // special one-character shortcuts
    if (scoretext.size() == 1)
    {
        const std::size_t prefix_size = static_cast<std::size_t>(scoretext.data() - scoreline.data());
        switch (scoretext.front())
        {
        case 'F': // domain-shortened FROM line
            shortcut_scoreline.assign(scoreline.data(), prefix_size);
            shortcut_scoreline += file_exp("from: %y");
            scoreline = shortcut_scoreline;
            break;

        case 'S': // current subject
        {
            const std::string subject = fetch_cache(g_nav.target.num, SUBJ_LINE, true);
            if (subject.empty())
            {
                fmt::print("No subject: score entry aborted.\n");
                return;
            }
            std::string_view subject_text{subject};
            if (subject_text.size() >= 4 && subject_text[0] == 'R' && subject_text[1] == 'e' //
                && subject_text[2] == ':' && subject_text[3] == ' ')
            {
                subject_text.remove_prefix(4);
            }
            shortcut_scoreline.assign(scoreline.data(), prefix_size);
            shortcut_scoreline += "subject: ";
            // Preserve the historical LINE_BUF_LEN-derived subject limit.
            shortcut_scoreline.append(subject_text.substr(0, 900));
            scoreline = shortcut_scoreline;
            break;
        }

        default:
            fmt::print("\nBad scorefile line: |{}| (not added)\n", line);
            return;
        }
        fmt::print("{}\n", scoreline);
    }

    // test the scoring line unless filechar is '!' (meaning do it now)
    if (!g_score_compiler.do_line(scoreline, filechar != '!'))
    {
        fmt::print("Bad score line (ignored)\n");
        return;
    }
    if (filechar == '!')
    {
        return; // don't actually append to file
    }
    std::string output_scoreline{scoreline};
    if (!output_scoreline.empty() && output_scoreline.back() == '\n')
    {
        output_scoreline.pop_back();
    }
    std::string_view output_text{output_scoreline};
    if (!output_text.empty() && output_text.front() != '#' &&
        !std::isalpha(static_cast<unsigned char>(output_text.front())))
    {
        const std::size_t lower_start = output_text.find_first_not_of(" \t");
        if (lower_start != std::string_view::npos && output_text[lower_start] != '#')
        {
            for (std::size_t offset = lower_start; offset < output_scoreline.size(); ++offset)
            {
                char &value = output_scoreline[offset];
                if (std::isupper(static_cast<unsigned char>(value)))
                {
                    value = static_cast<char>(std::tolower(static_cast<unsigned char>(value)));
                }
            }
        }
    }
    std::string filename;
    if (filechar == '"') // do local group
    {
        // Note: should probably be changed to use sf_ file functions
        filename = get_env_var("SCOREDIR", DEFAULT_SCOREDIR);
        filename += "/%C";
    }
    else if (filechar == '*') // do global scorefile
    {
        // Note: should probably be changed to use sf_ file functions
        filename = get_env_var("SCOREDIR", DEFAULT_SCOREDIR);
        filename += "/global";
    }
    else
    {
        const std::string &abbreviation = g_score_compiler.abbr[static_cast<unsigned char>(filechar)];
        if (abbreviation.empty())
        {
            fmt::print("\nBad file abbreviation: {}\n", filechar);
            return;
        }
        filename = abbreviation;
    }
    const fs::path score_file{file_exp(sf_cmd_fname(filename))}; // allow shortcuts
    // make sure directory exists...
    std::error_code error;
    fs::create_directories(score_file.parent_path(), error);
    g_score_cache.file_clear();
    std::ofstream output{score_file, std::ios::app};
    if (output)
    {
        output << output_scoreline << '\n'; // open (or create) for append
    }
    else // unsuccessful in opening file
    {
        fmt::print("\nCould not open (for append) file {}\n", score_file.generic_string());
    }
}

// returns a lowercased copy of the header line type h
static std::string sf_get_line(ArticleNum a, HeaderLineType h)
{
    std::string      cached_line;
    std::string_view line;

    if (h <= SOME_LINE)
    {
        fmt::print("sf_get_line({},{}): bad header type\n", a.value_of(), static_cast<int>(h));
        fmt::print("(Internal error: header number too low)\n");
        return {};
    }
    if (h >= HEAD_LAST)
    {
        if (h - HEAD_LAST < size_cast<int>(g_score_rules.extra_headers))
        {
            line = sf_get_extra_header(a, h - HEAD_LAST);
        }
        else
        {
            fmt::print("sf_get_line({},{}): bad header type\n", a.value_of(), static_cast<int>(h));
            fmt::print("(Internal error: header number too high)\n");
            return {};
        }
    }
    else if (h == SUBJ_LINE)
    {
        const std::string subject = fetch_cache(a, h, true); // get compressed copy
        if (!subject.empty())
        {
            cached_line = subject;
            line = cached_line;
        }
    }
    else
    {
        cached_line = prefetch_lines_copy(a,h);
        line = cached_line;
    }
    std::string result{line.substr(0, LINE_BUF_LEN - 1)};
    for (char &ch : result)
    {
        if (std::isupper(ch))
        {
            ch = static_cast<char>(std::tolower(ch));
        }
    }
    return result;
}

// given an index into g_score_rules.entries, print information about that index
static void sf_print_match(int indx)
{
    int  i;
    int  level; // level is initialized iff used

    for (i = indx; i >= 0; i--)
    {
        int j = g_score_rules.entries[i].head_type;
        if (j == SF_FILE_MARK_START)  // found immediate inclusion.
        {
            break;
        }
        if (j == SF_FILE_MARK_END)      // found included file, skip
        {
            int tmplevel = g_score_rules.entries[i].score;
            int k;
            for (k = i; k >= 0; k--)
            {
                if (g_score_rules.entries[k].head_type == SF_FILE_MARK_START //
                    && g_score_rules.entries[k].score == tmplevel)
                {
                    break;      // inner for loop
                }
            }
            i = k;      // will be decremented again
        }
    }
    if (i >= 0)
    {
        level = g_score_rules.entries[i].score;
    }
    // print the file markers.
    for (; i >= 0; i--)
    {
        if (g_score_rules.entries[i].head_type == SF_FILE_MARK_START //
            && g_score_rules.entries[i].score <= level)
        {
            level--;    // go out...
            for (int k = 0; k < level; k++)
            {
                fmt::print(".");            // make putchar later?
            }
            fmt::print("From file: {}\n", g_score_rules.entries[i].str1);
            if (level == 0)             // top level
            {
                break;          // out of the big for loop
            }
        }
    }
    const std::string_view pattern = (g_score_rules.entries[indx].flags & 1) ? "pattern " : "";

    std::string_view head_name;
    if (g_score_rules.entries[indx].head_type >= HEAD_LAST)
    {
        head_name = g_score_rules.extra_headers[g_score_rules.entries[indx].head_type - HEAD_LAST];
    }
    else
    {
        head_name = g_header_rules.type[g_score_rules.entries[indx].head_type].name;
    }
    fmt::print("{} {}{}: {}", g_score_rules.entries[indx].score, pattern, head_name, g_score_rules.entries[indx].str1);
    if (!g_score_rules.entries[indx].str2.empty())
    {
        fmt::print("*{}", g_score_rules.entries[indx].str2);
    }
    fmt::print("\n");
}



void sf_edit_file(std::string_view filespec)
{
    if (filespec.empty())
    {
        return;         // empty, do nothing (error later?)
    }
    char filechar = filespec.front();
    std::string file_name;
    // if more than one character use as filename
    if (filespec.size() > 1)
    {
        file_name.assign(filespec);
    }
    else if (filechar == '"')   // edit local group
    {
        // Note: should probably be changed to use sf_ file functions
        file_name = (fs::path{get_env_var("SCOREDIR", DEFAULT_SCOREDIR)} / "%C").generic_string();
    }
    else if (filechar == '*')   // edit global scorefile
    {
        // Note: should probably be changed to use sf_ file functions
        file_name = (fs::path{get_env_var("SCOREDIR", DEFAULT_SCOREDIR)} / "global").generic_string();
    }
    else        // abbreviation
    {
        const std::string &abbreviation = g_score_compiler.abbr[static_cast<unsigned char>(filechar)];
        if (abbreviation.empty())
        {
            fmt::print("\nBad file abbreviation: {}\n", filechar);
            return;
        }
        file_name = abbreviation;
    }
    const std::string fname_noexpand{sf_cmd_fname(file_name)};
    const fs::path    expanded_file{file_exp(fname_noexpand)};
    // make sure directory exists...
    std::error_code error;
    fs::create_directories(expanded_file.parent_path(), error);
    if (!error)
    {
        (void)edit_file(fname_noexpand);
        g_score_cache.file_clear();
    }
    else
    {
        fmt::print("Can't make {}\n", expanded_file.generic_string());
    }
}
