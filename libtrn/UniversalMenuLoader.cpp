/* UniversalMenuLoader.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/UniversalMenuLoader.h>

#include "univ-private.h"

#include <algorithm>
#include <cassert>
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
#include <trn/final.h>
#include <trn/head.h>
#include <trn/help.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rcstuff.h>
#include <trn/rt-page.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/score.h>
#include <trn/string-algos.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/univ.h>
#include <trn/url.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>
#include <utility>

namespace fs = std::filesystem;

static void univ_add_mask(std::string_view desc, std::string_view mask)
{
    UniversalItem          *ui = g_univ.add(UniversalGroupMaskData{}, desc);
    UniversalGroupMaskData &group_mask = ui->group_mask();
    group_mask.mask_list.assign(mask);
    group_mask.title.assign(desc);
}

static void univ_add_file(std::string_view desc, std::string_view fname, std::string_view label)
{
    UniversalItem           *ui = g_univ.add(UniversalConfigFileData{}, desc);
    UniversalConfigFileData &config_file = ui->config_file();
    config_file.title.assign(desc);
    config_file.fname = fname;
    if (!label.empty())
    {
        config_file.label.assign(label);
    }
}

static void univ_add_text_file(std::string_view desc, std::string_view name)
{
    UniversalItem   *ui;
    fs::path         file_name{name};
    std::string_view s{name};

    switch (s.empty() ? '\0' : s.front())
    {
    // later add URL handling
    case ':':
        s.remove_prefix(1);
        // FALL THROUGH

    default:
    {
        // XXX later have error checking on length
        const fs::path current_file{g_univ.fname};
        file_name = current_file.has_parent_path() ? current_file.parent_path() : fs::path{"/"};
        file_name /= s;
    }
        // FALL THROUGH

    case '~': // ...or full file names
    case '%':
    case '/':
        ui = g_univ.add(UniversalTextFile{}, desc);
        ui->text_file().fname = file_exp(file_name.generic_string());
        break;
    }
}

//
//  Match text and pattern, return true, false.
//
static bool univ_do_match(std::string_view text, std::string_view pattern)
{
    while (!pattern.empty())
    {
        if (pattern.front() == '*')
        {
            const std::size_t pattern_start = pattern.find_first_not_of('*');
            if (pattern_start == std::string_view::npos)
            {
                // Trailing star matches everything.
                return true;
            }
            pattern.remove_prefix(pattern_start);
            while (!text.empty())
            {
                if (univ_do_match(text, pattern))
                {
                    return true;
                }
                text.remove_prefix(1);
            }
            return false;
        }
        if (text.empty() || text.front() != pattern.front())
        {
            return false;
        }
        text.remove_prefix(1);
        pattern.remove_prefix(1);
    }
    return text.empty();
}

// type: 0=newsgroup, 1=virtual (more in future?)
void UniversalMenuLoader::use_pattern(std::string_view pattern, int type)
{
    NewsgroupData *np;

    if (pattern.empty())
    {
        fmt::print("\ngroup pattern: empty regular expression\n");
        return;
    }
    // XXX later: match all newsgroups in current datasrc to the pattern.
    // XXX later do a quick check to see if the group is a simple one.

    if (pattern.front() == '!')
    {
        pattern.remove_prefix(1);
        switch (type)
        {
        case 0:
            for (UniversalItem &item : univ_items())
            {
                const UniversalNewsgroup *newsgroup = std::get_if<UniversalNewsgroup>(&item.m_data);
                if (newsgroup == nullptr)
                {
                    continue;
                }
                if (item.m_state == UIS_NORMAL && univ_do_match(newsgroup->ng, pattern))
                {
                    item.m_state = UIS_DESELECTED;
                }
            }
            break;

        case 1:
            for (UniversalItem &item : univ_items())
            {
                const UniversalVirtualGroup *vgroup = std::get_if<UniversalVirtualGroup>(&item.m_data);
                if (vgroup == nullptr)
                {
                    continue;
                }
                if (item.m_state == UIS_NORMAL && univ_do_match(vgroup->ng, pattern))
                {
                    item.m_state = UIS_DESELECTED;
                }
            }
            break;
        }
    }
    else
    {
        switch (type)
        {
        case 0:
            for (np = g_ng_order.first(); np; np = newsgroup_next(np))
            {
                if (univ_do_match(np->rc_line(), pattern))
                {
                    g_univ.add_group(np->rc_line(), np->rc_line());
                }
            }
            break;

        case 1:
            for (np = g_ng_order.first(); np; np = newsgroup_next(np))
            {
                if (univ_do_match(np->rc_line(), pattern))
                {
                    g_vg_builder.add_virtual_group(np->rc_line());
                }
            }
            break;
        }
    }
}

// interprets a line of newsgroups, adding or subtracting each pattern
// Newsgroup patterns are separated by spaces and/or commas
void UniversalMenuLoader::use_group_line(std::string_view line, int type)
{
    if (line.empty())
    {
        return;
    }

    // newsgroup patterns will be separated by space(s) and/or comma(s)
    while (!line.empty())
    {
        const std::size_t pattern_start = line.find_first_not_of(" ,");
        if (pattern_start == std::string_view::npos)
        {
            break;
        }
        line.remove_prefix(pattern_start);
        const std::size_t pattern_end = line.find_first_of(" ,");
        if (pattern_end == std::string_view::npos)
        {
            use_pattern(line, type);
            break;
        }
        use_pattern(line.substr(0, pattern_end), type);
        line.remove_prefix(pattern_end);
    }
}

// returns true on success, false otherwise
bool UniversalMenuLoader::use_file(std::string_view fname, std::string_view label)
{
    bool begin_top = true; // default assumption (might be changed later)

    std::string_view file_name = fname;
    std::string      open_name{file_name};
    bool             have_open_name = true;
    // open URLs and translate them into local temporary filenames
    if (string_case_equal(std::string_view{open_name}.substr(0, 4), "URL:"))
    {
        open_name = temp_filename();
        g_univ.tmp_file = open_name;

        if (!url_get(file_name.substr(4), open_name))
        {
            have_open_name = false;
        }
        begin_top = false; // we will need a "begin group"
    }
    else if (!file_name.empty() && file_name.front() == ':') // relative to last file's directory
    {
        fmt::print("Colon filespec not supported for |{}|\n", open_name);
        have_open_name = false;
    }
    if (!have_open_name)
    {
        return false;
    }
    begin_found = begin_top;
    begin_label.clear();
    if (!label.empty())
    {
        begin_label = label;
    }
    std::ifstream input{file_exp(open_name)};
    if (!input)
    {
        return false; // unsuccessful (XXX: complain)
    }
    // Later considerations:
    // 1. Long lines
    // 2. Backslash continuations
    //
    std::string line;
    while (std::getline(input, line))
    {
        if (!do_line(line))
        {
            break; // end of useful file
        }
    }
    if (!begin_found)
    {
        fmt::print("\"begin group\" not found.\n");
    }
    if (!begin_label.empty())
    {
        fmt::print("label not found: {}\n", begin_label);
    }
    if (g_vg_builder.virt_pass_needed)
    {
        g_vg_builder.virt_pass();
    }
    g_univ.sort();
    return true;
}

bool UniversalMenuLoader::include_file(std::string_view fname)
{
    const std::string old_univ_fname = g_univ.fname;
    g_univ.fname = fname;
    bool retval = use_file(g_univ.fname, {});
    g_univ.fname = old_univ_fname;
    return retval;
}

// do the '$' extensions of the line.
void UniversalMenuLoader::do_line_ext1(std::string_view desc, std::string_view line)
{
    if (line.empty())
    {
        return;
    }
    line.remove_prefix(1);
    if (line.empty())
    {
        return;
    }
    switch (line.front())
    {
    case 'v':
    {
        line.remove_prefix(1);
        if (line.empty())
        {
            break;
        }
        switch (line.front())
        {
        case '0': // test vector: "desc" $v0
            line.remove_prefix(1);
            (void) univ_add_virt_num(!desc.empty() ? desc : line, "news.software.readers", ArticleNum{15000});
            break;

        case '1': // "desc" $v1 1500 news.admin
        {
            line.remove_prefix(1);
            const std::size_t number_start = line.find_first_not_of(" \f\n\r\t\v");
            if (number_start == std::string_view::npos)
            {
                break;
            }
            line.remove_prefix(number_start);
            std::size_t number_end = line.find_first_not_of("0123456789");
            if (number_end == std::string_view::npos)
            {
                number_end = line.size();
            }
            const std::string_view art_num_text = line.substr(0, number_end);
            long                   art_num{};
            if (!art_num_text.empty())
            {
                (void) std::from_chars(art_num_text.data(), art_num_text.data() + art_num_text.size(), art_num);
            }
            if (number_end < line.size())
            {
                (void) univ_add_virt_num(!desc.empty() ? desc : line, line.substr(number_end + 1), ArticleNum{art_num});
            }
            break;
        }

        case 'g': // $vg [scorenum] news.* !news.foo.*
        {
            line.remove_prefix(1);
            const std::size_t pattern_start = line.find_first_not_of(" \f\n\r\t\v");
            if (pattern_start == std::string_view::npos)
            {
                break;
            }
            line.remove_prefix(pattern_start);
            std::string_view score_text = line;
            if (!score_text.empty() && (score_text.front() == '+' || score_text.front() == '-'))
            {
                score_text.remove_prefix(1);
            }
            const std::size_t score_offset = static_cast<std::size_t>(score_text.data() - line.data());
            const std::size_t score_digits_end = score_text.find_first_not_of("0123456789");
            const std::size_t score_end =
                score_digits_end == std::string_view::npos ? line.size() : score_digits_end + score_offset;
            if (score_end < line.size() && std::isspace(static_cast<unsigned char>(line[score_end])))
            {
                score_text = line.substr(0, score_end);
                bool negative = false;
                if (!score_text.empty() && (score_text.front() == '+' || score_text.front() == '-'))
                {
                    negative = score_text.front() == '-';
                    score_text.remove_prefix(1);
                }
                int score{};
                if (!score_text.empty())
                {
                    (void) std::from_chars(score_text.data(), score_text.data() + score_text.size(), score);
                }
                g_vg_builder.min_score = negative ? -score : score;
                g_vg_builder.use_min_score = true;
                line.remove_prefix(score_end + 1);
            }
            use_group_line(line, 1);
            g_vg_builder.use_min_score = false;
            break;
        }
        }
        break;
    }

    case 't': // text file
        line.remove_prefix(1);
        if (line.empty())
        {
            break;
        }
        switch (line.front())
        {
        case '0': // test vector: "desc" $t0
            line.remove_prefix(1);
            univ_add_text_file(!desc.empty() ? desc : line, "/home/c/caadams/ztext");
            break;
        }
        break;

    default:
        break;
    }
}

// returns false when no more lines should be interpreted
bool UniversalMenuLoader::do_line(std::string_view line)
{
    std::string relative_file;

    if (!line.empty() && line.back() == '\n')
    {
        line.remove_suffix(1);
    }

    const std::size_t line_start = line.find_first_not_of(" \f\n\r\t\v");
    if (line_start == std::string_view::npos)
    {
        return true; // empty line
    }
    line.remove_prefix(line_start);

    if (!begin_found)
    {
        if (!string_case_equal(line.substr(0, 11), "begin group"))
        {
            return true; // wait until "begin group" is found
        }
        begin_found = true;
    }
    if (!begin_label.empty())
    {
        if (line.size() >= 2 && line[0] == '>' && line[1] == ':' && line.substr(2) == begin_label)
        {
            begin_label.clear(); // interpret starting at next line
        }
        return true;
    }
    line_desc.clear();
    if (line.front() == '"') // description name
    {
        std::string_view description_text = line.substr(1);
        std::string      description;
        description.reserve(description_text.size());
        std::size_t description_size{};
        while (description_size < description_text.size())
        {
            if (description_text[description_size] == '\\' && description_size + 1 < description_text.size() &&
                description_text[description_size + 1] == '"')
            {
                ++description_size;
            }
            else if (description_text[description_size] == '"')
            {
                break;
            }
            description += description_text[description_size];
            ++description_size;
        }
        if (description_size == description_text.size())
        {
            fmt::print("univ: unmatched quote in string:\n\"{}\"\n", description);
            return true;
        }
        line_desc = description;
        line.remove_prefix(description_size + 2);
    }
    const std::size_t text_start = line.find_first_not_of(" \f\n\r\t\v");
    line = text_start == std::string_view::npos ? std::string_view{} : line.substr(text_start);
    const std::string_view desc{line_desc};
    if (string_case_equal(line.substr(0, 9), "end group"))
    {
        return false;
    }
    if (string_case_equal(line.substr(0, 4), "URL:"))
    {
        std::string_view  label;
        const std::size_t label_pos = line.find('>');
        if (label_pos != std::string_view::npos && label_pos + 1 < line.size())
        {
            label = line.substr(label_pos + 1);
            // XXX later do more error checking
        }
        // description defaults to name
        univ_add_file(!desc.empty() ? desc : line, line, label);
    }
    else if (!line.empty())
    {
        switch (line.front())
        {
        case '#': // comment
            break;

        case ':': // relative to g_univ.fname
            if (!g_univ.fname.empty())
            {
                const fs::path current_file{g_univ.fname};
                fs::path relative_path = current_file.has_parent_path() ? current_file.parent_path() : fs::path{"/"};
                relative_path /= line.substr(1);
                relative_file = relative_path.generic_string();
                line = relative_file;
            } // XXX later have else which will complain
            // FALL THROUGH

        case '~': // ...or full file names
        case '%':
        case '/':
        {
            std::string       file_name{line};
            std::string       label;
            const std::size_t label_pos = file_name.find('>');
            if (label_pos != std::string::npos)
            {
                label = file_name.substr(label_pos + 1);
                file_name.erase(label_pos);
            }
            // description defaults to name
            univ_add_file(!desc.empty() ? desc : std::string_view{file_name}, file_exp(file_name), label);
            break;
        }

        case '-': // label within same file
            if (line.size() < 2 || line[1] != '>')
            {
                // XXX give an error message later
                break;
            }
            line.remove_prefix(2);
            univ_add_file(!desc.empty() ? desc : line, g_univ.fname, line);
            break;

        case '>':
            if (line.size() >= 2 && line[1] == ':')
            {
                return false; // label found, end of previous block
            }
            break; // just ignore the line (print warning later?)

        case '@':  // virtual newsgroup file
            break; // not used now

        case '&': // text file shortcut (for help files)
            line.remove_prefix(1);
            univ_add_text_file(!desc.empty() ? desc : line, line);
            break;

        case '$': // extension 1
            do_line_ext1(desc, line);
            break;

        default:
            // if there is a description, this must be a restriction list
            if (!desc.empty())
            {
                univ_add_mask(desc, line);
                break;
            }
            // one or more newsgroups instead
            use_group_line(line, 0);
            break;
        }
    }
    else if (!desc.empty())
    {
        univ_add_mask(desc, line);
    }
    return true; // continue reading
}
