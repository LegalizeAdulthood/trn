/* ScoreRuleCompiler.cpp
 *
 * A simple "proof of concept" scoring file for headers.
 * (yeah, right. :)
 */
// This file Copyright 1992, 1993 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/ScoreRuleCompiler.h>

#include "scorefile-private.h"
#include <cctype>
#include <charconv>
#include <config/common.h>
#include <config/env.h>
#include <config/string_case_compare.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fmt/format.h>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <trn/cache.h>
#include <trn/CompiledRegex.h> // regex matches
#include <trn/head.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rt-util.h>
#include <trn/score.h> // shared stuff...
#include <trn/scorefile-internal.h>
#include <trn/size_cast.h>
#include <trn/string-algos.h>
#include <trn/terminal.h> // finish_command()
#include <trn/url.h>
#include <trn/util.h>
#include <util/env.h> // get_val
#include <util/util2.h>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

static void sf_exclude_file(std::string_view fname)
{
    const ScoreRules::ExcludeResult result = g_score_rules.exclude_file(fname);
    if (result == ScoreRules::ExcludeResult::NOT_INCLUDED)
    {
        fmt::print("Exclude: file |{}| was not included\n", fname);
        return;
    }
    if (result == ScoreRules::ExcludeResult::INCOMPLETE)
    {
        fmt::print("Exclude: file |{}| is incomplete at exclusion command\n", fname);
        // insert more explanation later?
        return;
    }

#ifdef UNDEF
    // Deal with exclusion of all scorefile entries.
    // This cannot happen since the exclusion command has to be within a
    // file.  Code kept in case online exclusions allowed later.
    if (g_score_rules.num_entries == 0)
    {
        return;
    }
#endif
    if (g_sf_verbose)
    {
        fmt::print("Excluded file: {}\n", fname);
    }
}

// returns true if good command, false otherwise
bool ScoreRuleCompiler::do_command(std::string_view cmd, bool check)
{
    const std::size_t      command_end = cmd.find_first_of(" \t=");
    const std::string_view command = cmd.substr(0, command_end);
    const std::string_view arguments =
        command_end == std::string_view::npos ? std::string_view{} : cmd.substr(command_end);

    if (command == "killthreshold" || command == "newauthor" || command == "reply")
    {
        std::string_view argument{arguments};
        argument.remove_prefix(std::min(argument.find_first_not_of(" \t="), argument.size()));
        std::string_view number{argument};
        if (!number.empty() && number.front() == '+')
        {
            number.remove_prefix(1);
        }
        int                          score{};
        const std::from_chars_result result = std::from_chars(number.data(), number.data() + number.size(), score);
        if (result.ec != std::errc{})
        {
            if (command == "reply")
            {
                fmt::print("\nBad reply command: {}\n", cmd);
            }
            else
            {
                fmt::print("\nBad {}: {}", command, cmd);
            }
            return false;
        }
        if (check)
        {
            return true;
        }
        int head_type;
        if (command == "killthreshold")
        {
            head_type = SF_KILL_THRESHOLD;
        }
        else if (command == "newauthor")
        {
            head_type = SF_NEW_AUTHOR;
        }
        else
        {
            head_type = SF_REPLY;
        }
        g_score_rules.append(ScoreFileEntry{head_type, score, {}, {}, nullptr, 0});
        return true;
    }
    if (command == "savescores")
    {
        std::string_view argument{arguments};
        argument.remove_prefix(std::min(argument.find_first_not_of(" \t="), argument.size()));
        const std::string_view value = argument.substr(0, argument.find_first_of(" \t"));
        if (value == "off")
        {
            if (!check)
            {
                g_scoring.save_scores = false;
            }
            return true;
        }
        if (!argument.empty())
        {
            if (!check)
            {
                g_scoring.save_scores = true;
            }
            return true;
        }
        fmt::print("Bad savescores command: |{}|\n", cmd);
        return false;
    }
    if (command == "include" || command == "exclude")
    {
        if (check)
        {
            return true;
        }
        std::string_view argument{arguments};
        argument = skip_hor_space(argument);
        if (argument.empty())
        {
            fmt::print("Bad {} command (missing filename)\n", command);
            return false;
        }
        if (command == "include")
        {
            do_file(file_exp(sf_cmd_fname(argument)));
        }
        else
        {
            sf_exclude_file(file_exp(sf_cmd_fname(argument)));
        }
        return true;
    }
    if (command == "header")
    {
        std::string_view argument{arguments};
        argument.remove_prefix(std::min(argument.find_first_not_of(" \t="), argument.size()));
        const std::size_t colon = argument.find(':');
        if (colon == std::string_view::npos)
        {
            fmt::print("\nBad header command (missing :)\n{}\n", cmd);
            return false;
        }
        if (check)
        {
            return true;
        }
        g_score_rules.add_extra_header(argument.substr(0, colon));
        return true;
    }
    if (command == "begin" || command == "end")
    {
        return true;
    }
    if (command == "file")
    {
        if (check)
        {
            return true;
        }
        std::string_view argument{arguments};
        argument = skip_hor_space(argument);
        if (argument.empty())
        {
            fmt::print("Bad file command (missing parameters)\n");
            return false;
        }
        const char abbreviation = argument.front();
        argument.remove_prefix(1);
        argument = skip_hor_space(argument);
        if (argument.empty())
        {
            fmt::print("Bad file command (missing parameters)\n");
            return false;
        }
        abbr[static_cast<unsigned char>(abbreviation)] = sf_cmd_fname(argument);
        return true;
    }
    if (command == "newsclip")
    {
        fmt::print("Newsclip is no longer supported.\n");
        return false;
    }
    // no command matched
    fmt::print("Unknown command: |{}|\n", cmd);
    return false;
}

std::string_view ScoreRuleCompiler::free_form(std::string_view keyword, std::string_view remaining)
{
    if (keyword == "pattern")
    {
        pattern_status = true;
        remaining = skip_hor_space(remaining);
        return remaining;
    }
    fmt::print("Scorefile freeform: unknown key: |{}|\n", keyword);
    return {};
}

// bool check;           // if true, just check the line, don't act.
bool ScoreRuleCompiler::do_line(std::string_view line, bool check)
{
    const std::size_t nul = line.find('\0');
    if (nul != std::string_view::npos)
    {
        line = line.substr(0, nul);
    }
    if (line.empty())
    {
        return true; // very empty line
    }
    if (line.back() == '\n')
    {
        line.remove_suffix(1);
    }
    if (line.empty())
    {
        return true;
    }

    const char ch = line.front();
    if (ch == '#') // comment
    {
        return true;
    }

    // reset any per-line bitflags
    pattern_status = false;

    if (std::isalpha(static_cast<unsigned char>(ch))) // command line
    {
        return do_command(line, check);
    }

    // skip whitespace
    line = skip_hor_space(line);
    if (line.empty() || line.front() == '#')
    {
        return true; // line was whitespace or comment after whitespace
    }
    // convert line to lowercase (make optional later?)
    std::string normalized_line{line};
    for (char &value : normalized_line)
    {
        if (std::isupper(static_cast<unsigned char>(value)))
        {
            value = static_cast<char>(std::tolower(static_cast<unsigned char>(value)));
        }
    }
    const std::string_view normalized_text{normalized_line};
    const std::size_t      header_start = normalized_text.find_first_not_of("0123456789+- \t");
    const std::string_view score_text = normalized_text.substr(0, std::min(header_start, normalized_text.size()));
    std::string_view       score_digits{score_text};
    bool                   negative_score = false;
    if (!score_digits.empty() && (score_digits.front() == '+' || score_digits.front() == '-'))
    {
        negative_score = score_digits.front() == '-';
        score_digits.remove_prefix(1);
    }
    int score{};
    if (!score_digits.empty() && score_digits.front() != '+' && score_digits.front() != '-')
    {
        const std::from_chars_result score_result =
            std::from_chars(score_digits.data(), score_digits.data() + score_digits.size(), score);
        if (score_result.ec != std::errc{} || score_result.ptr == score_digits.data())
        {
            score = 0;
        }
        else if (negative_score)
        {
            score = -score;
        }
    }
    if (score == 0) // it might not be a number
    {
        const bool text_zero = !score_text.empty() && (score_text.front() == '0' ||
                                                       ((score_text.front() == '+' || score_text.front() == '-') &&
                                                        score_text.size() > 1 && score_text[1] == '0'));
        if (!text_zero)
        {
            fmt::print("\nBad scorefile line:\n|{}|\n", normalized_text);
            return false;
        }
    }
    if (header_start == std::string_view::npos)
    {
        fmt::print("Scorefile entry error error (freeform parse).  Line was:\n|{}|\n", normalized_text);
        return false;
    }
    std::string_view line_rest = normalized_text.substr(header_start);
    std::string_view header;
    std::string_view pattern;
    while (true)
    {
        const std::size_t      keyword_end = line_rest.find_first_of(" \t");
        const std::string_view keyword = line_rest.substr(0, keyword_end);
        if (!keyword.empty() && keyword.back() == ':') // did header
        {
            header = keyword.substr(0, keyword.size() - 1);
            pattern = keyword_end == std::string_view::npos ? std::string_view{} : line_rest.substr(keyword_end);
            pattern = skip_hor_space(pattern);
            break; // go to set header routine
        }
        const std::string_view remaining =
            keyword_end == std::string_view::npos ? std::string_view{} : line_rest.substr(keyword_end);
        line_rest = free_form(keyword, remaining);
        if (line_rest.empty()) // used up all the line's text, or error
        {
            fmt::print("Scorefile entry error error (freeform parse).  Line was:\n|{}|\n", normalized_text);
            return false; // error
        }
    } // while
    int j = g_header_rules.set_line_type(header);
    if (j == SOME_LINE)
    {
        j = g_score_rules.check_extra_headers(header);
        if (j >= 0)
        {
            j += HEAD_LAST;
        }
        else
        {
            fmt::print("Unknown score header type.  Line follows:\n|{}|\n", normalized_text);
            return false;
        }
    }
    if (pattern.empty()) // no pattern
    {
        fmt::print("Empty score pattern.  Line follows:\n|{}|\n", normalized_text);
        return false;
    }
    if (check)
    {
        return true; // limits of check
    }
    ScoreFileEntry entry{};
    entry.head_type = j;
    entry.score = score;
    if (pattern_status) // in pattern matching mode
    {
        entry.flags |= 1;
        entry.str1.assign(pattern);
        compex = new CompiledRegex;
        compex->init_compex();
        // compile arguments:
        // 1st is COMPEX to store compiled regex in
        // 2nd is search string
        // 3rd should be true if the search string is a regex
        // 4th is true for case-insensitivity
        const std::string_view compile_error = compex->compile(entry.str1, true, true);
        if (!compile_error.empty())
        {
            fmt::print("Bad pattern : |{}|\n", pattern);
            fmt::print("Compex returns: |{}|\n", compile_error);
            compex->free_compex();
            delete compex;
            compex = nullptr;
            entry.compex = nullptr;
            g_score_rules.append(std::move(entry));
            return false;
        }
        entry.compex = compex;
    }
    else
    {
        entry.flags &= 0xfe;
        entry.str2.clear();
        // Note: consider allowing * wildcard on other header filenames
        if (j == FROM_LINE) // may have * wildcard
        {
            const std::size_t separator = pattern.find('*');
            if (separator != std::string_view::npos)
            {
                entry.str2.assign(pattern.substr(separator + 1));
                pattern = pattern.substr(0, separator);
            }
        }
        entry.str1.assign(pattern);
    }
    g_score_rules.append(std::move(entry));
    return true;
}

void ScoreRuleCompiler::do_file(std::string_view fname)
{
    const std::string filename{fname};
    int               sf_fp = g_score_cache.open_file(filename);
    if (sf_fp < 0)
    {
        return;
    }
    file_level++;
    if (g_sf_verbose)
    {
        for (int i = 1; i < file_level; i++)
        {
            fmt::print("."); // maybe later putchar...
        }
        fmt::print("Score file: {}\n", filename);
    }
    g_score_rules.begin_file(filename, file_level);

    const ScoreFile &file = g_score_cache.files[static_cast<std::size_t>(sf_fp)];
    for (const std::string &s : file.lines)
    {
        (void) do_line(s, false);
    }
    g_score_rules.end_file(filename, file_level);
    file_level--;
}
