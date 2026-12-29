/* HtmlRenderer.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/HtmlRenderer.h>

#include "mime-private.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <config/common.h>
#include <config/env.h>
#include <config/path_list.h>
#include <config/string_case_compare.h>
#include <cstdio>
#include <fmt/format.h>
#include <fstream>
#include <string>
#include <string_view>
#include <trn/art.h>
#include <trn/artio.h>
#include <trn/artstate.h>
#include <trn/decode.h>
#include <trn/head.h>
#include <trn/mime-internal.h>
#include <trn/ng.h>
#include <trn/respond.h>
#include <trn/size_cast.h>
#include <trn/string-algos.h>
#include <trn/terminal.h>
#include <trn/utf.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>
#include <utility>
#include <vector>

enum TagFlags : std::uint16_t
{
    TF_NONE = 0x0000,
    TF_BLOCK = 0x0001, // This implies TF_HAS_CLOSE
    TF_HAS_CLOSE = 0x0002,
    TF_NL = 0x0004,
    TF_P = 0x0008,
    TF_BR = 0x0010,
    TF_LIST = 0x0020,
    TF_HIDE = 0x0040,
    TF_SPACE = 0x0080,
    TF_TAB = 0x0100
};
DECLARE_FLAGS_ENUM(TagFlags, std::uint16_t);

// NOTE: This must match tagattr in mime.cpp
enum
{
    TAG_BLOCKQUOTE = 0,
    TAG_BR,
    TAG_DIV,
    TAG_HR,
    TAG_IMG,
    TAG_LI,
    TAG_OL,
    TAG_P,
    TAG_PRE,
    TAG_SCRIPT,
    TAG_STYLE,
    TAG_TD,
    TAG_TH,
    TAG_TR,
    TAG_TITLE,
    TAG_UL,
    TAG_XML,
    LAST_TAG,
};

struct HtmlTag
{
    std::string_view name;
    TagFlags         flags;
};

#ifdef USE_UTF_HACK
#define CODE_POINT_MAX 0x7FFFFFFFL
#else
#define CODE_POINT_MAX 0x7F
#endif

// clang-format off
static const HtmlTag s_tag_attr[LAST_TAG] = {
    // name        flags
    {"blockquote", TF_BLOCK | TF_P | TF_NL                 },
    {"br",         TF_NL | TF_BR                           },
    {"div",        TF_BLOCK | TF_NL                        },
    {"hr",         TF_NL                                   },
    {"img",        TF_NONE                                 },
    {"li",         TF_NL                                   },
    {"ol",         TF_BLOCK | TF_P | TF_NL | TF_LIST       },
    {"p",          TF_HAS_CLOSE | TF_P | TF_NL             },
    {"pre",        TF_BLOCK | TF_P | TF_NL                 },
    {"script",     TF_BLOCK | TF_HIDE                      },
    {"style",      TF_BLOCK | TF_HIDE                      },
    {"td",         TF_TAB                                  },
    {"th",         TF_TAB                                  },
    {"tr",         TF_NL                                   },
    {"title",      TF_BLOCK | TF_HIDE                      },
    {"ul",         TF_BLOCK | TF_P | TF_NL | TF_LIST       },
    {"xml",        TF_BLOCK | TF_HIDE                      }, // non-standard but seen in the wild
};
// clang-format on

constexpr bool CLOSING_TAG = false;
constexpr bool OPENING_TAG = true;

struct NamedEntity
{
    std::string_view name;
    std::string_view replacement;
};

// clang-format off
static constexpr NamedEntity s_named_entities[] = {
    {"lt",       "<"},
    {"gt",       ">"},
    {"amp",      "&"},
    {"quot",     "\""},
    {"apo",      "'"},    // non-standard but seen in the wild
#ifndef USE_UTF_HACK
    {"nbsp",     " "},
    {"ensp",     " "},    // seen in the wild
    {"lsquo",    "'"},
    {"rsquo",    "'"},
    {"ldquo",    "\""},
    {"rdquo",    "\""},
    {"ndash",    "-"},
    {"mdash",    "-"},
    {"copy",     "(C)"},
    {"trade",    "(TM)"},
    {"zwsp",     ""},
    {"zwnj",     ""},
    {"ccedil",   "c"},    // per charsubst.cpp
    {"eacute",   "e"},
#else // USE_UTF_HACK
    {"nbsp",     "\xC2\xA0"},
    {"ensp",     "\xE2\x80\x82"},    // U+2002
    {"lsquo",    "\xE2\x80\x98"},
    {"rsquo",    "\xE2\x80\x99"},
    {"ldquo",    "\xE2\x80\x9C"},
    {"rdquo",    "\xE2\x80\x9D"},
    {"ndash",    "\xE2\x80\x93"},
    {"mdash",    "\xE2\x80\x94"},
    {"copy",     "\xC2\xA9"},
    {"trade",    "\xE2\x84\xA2"},
    {"zwsp",     "\xE2\x80\x8B"},
    {"zwnj",     "\xE2\x80\x8C"},
    {"ccedil",   "\xC3\xA7"},
    {"eacute",   "\xC3\xA9"},
#endif
};
// clang-format on

static bool named_entity_matches(const char *text, std::string_view name)
{
    for (std::size_t index = 0; index < name.size(); index++)
    {
        if (text[index] == '\0' ||
            static_cast<char>(std::tolower(static_cast<unsigned char>(text[index]))) != name[index])
        {
            return false;
        }
    }
    return true;
}

static bool at_utf8_grey_space(std::string_view text)
{
    const CodePoint scalar = decode_utf8_scalar(text).code_point;
    return scalar <= 0x20 || (scalar >= 0x7F && scalar < 0xA0) || scalar == 0x2028 || scalar == 0x2029;
}

static constexpr char s_letters[2] = {'a', 'A'};
static constexpr int  s_roman_values[] = {1000, 500, 100, 50, 10, 5, 1};

static std::string roman_numeral(int count, std::string_view letters)
{
    std::string result;
    for (int i = 0; count && i < 7; i++)
    {
        int value = s_roman_values[i];
        while (count >= value)
        {
            result.push_back(letters[static_cast<std::size_t>(i)]);
            count -= value;
        }
        const int subtract_index = (i | 1) + 1;
        if (subtract_index < 7)
        {
            value -= s_roman_values[subtract_index];
            if (count >= value)
            {
                result.push_back(letters[static_cast<std::size_t>(subtract_index)]);
                result.push_back(letters[static_cast<std::size_t>(i)]);
                count -= value;
            }
        }
    }
    return result;
}

static std::string_view find_attr(std::string_view str, std::string_view attr)
{
    std::size_t pos = 0;
    while ((pos = str.find('=', pos + 1)) != std::string_view::npos)
    {
        std::size_t attr_end = pos;
        while (attr_end > 0 && str[attr_end - 1] == ' ')
        {
            --attr_end;
        }
        std::size_t value_begin = pos + 1;
        while (value_begin < str.size() && str[value_begin] == ' ')
        {
            ++value_begin;
        }
        if (attr_end > attr.size() && str[attr_end - attr.size() - 1] == ' ' &&
            string_case_equal(str.substr(attr_end - attr.size(), attr.size()), attr))
        {
            const std::size_t value_end = str.find(' ', value_begin);
            return str.substr(value_begin, value_end == std::string_view::npos ? value_end : value_end - value_begin);
        }
    }
    return {};
}

void HtmlRenderer::filter_into(std::string &output, std::string_view input)
{
    const std::size_t      terminator = input.find('\0');
    const std::string      text{input.substr(0, terminator)};
    const std::string_view text_view{text};

    if (g_word_wrap_offset < 0)
    {
        normal_word_wrap = g_tc_COLS - 8;
        word_wrap_in_pre = 0;
    }
    else
    {
        normal_word_wrap = g_tc_COLS - g_word_wrap_offset;
        word_wrap_in_pre = normal_word_wrap;
    }

    if (normal_word_wrap <= 20)
    {
        normal_word_wrap = 0;
    }
    if (word_wrap_in_pre <= 20)
    {
        word_wrap_in_pre = 0;
    }
    word_wrap = flags & HF_IN_PRE ? word_wrap_in_pre : normal_word_wrap;
    if (!line_start)
    {
        line_start = static_cast<int>(output.size());
    }

    for (std::size_t pos = 0; pos < text.size(); pos++)
    {
        const std::string_view cursor_text = text_view.substr(pos);
        const char            *cursor = cursor_text.data();
        const char             current = cursor_text.front();
        if (flags & HF_IN_DQUOTE)
        {
            if (current == '"')
            {
                flags &= ~HF_IN_DQUOTE;
            }
            else
            {
                tag_word += current;
            }
        }
        else if (flags & HF_IN_SQUOTE)
        {
            if (current == '\'')
            {
                flags &= ~HF_IN_SQUOTE;
            }
            else
            {
                tag_word += current;
            }
        }
        else if (flags & HF_IN_TAG)
        {
            if (current == '>')
            {
                flags &= ~(HF_IN_TAG | HF_IN_COMMENT);
                if (!tag_word.empty() && tag_word.front() == '/')
                {
                    tag_action(output, std::string_view{tag_word}.substr(1), CLOSING_TAG);
                }
                else
                {
                    tag_action(output, tag_word, OPENING_TAG);
                }
                tag_word.clear();
            }
            else if (current == '-' && cursor[1] == '-')
            {
                pos++;
                flags |= HF_IN_COMMENT;
            }
            else if (current == '"')
            {
                flags |= HF_IN_DQUOTE;
            }
            else if (current == '\'')
            {
                flags |= HF_IN_SQUOTE;
            }
            else
            {
                tag_word += at_utf8_grey_space(cursor_text) ? ' ' : current;
            }
        }
        else if (flags & HF_IN_COMMENT)
        {
            if (current == '-' && cursor[1] == '-')
            {
                pos++;
                flags &= ~HF_IN_COMMENT;
            }
        }
        else if (current == '<')
        {
            tag_word.clear();
            tag_word.reserve(32);
            flags |= HF_IN_TAG;
        }
        else if (flags & HF_IN_HIDING)
        {
        }
        else if (current == '&' && cursor[1] == '#')
        {
            long int ncr = 0;
            int      ncr_found = 0;
            int      is_hex = cursor[2] == 'x';
            int      base = is_hex ? 16 : 10;
            int      i;
            for (i = 0;; i++)
            {
                int c = cursor[2 + is_hex + i];
                int v = s_index_hex[c];
                if (c == '\0' || v == XX || v > base)
                {
                    break;
                }
                ncr *= base;
                ncr += v;
            }
            if (i)
            {
                char det = cursor[2 + is_hex + i];
                if (det == ';')
                {
                    ncr_found = 2 + is_hex + i;
                }
                else if (!(det == '-' || std::isalnum(det))) // see html-spec.txt 3.2.1
                {
                    ncr_found = 1 + is_hex + i;
                }
            }
            if (ncr_found && ncr <= CODE_POINT_MAX)
            {
                if (ncr)
                {
                    output += encode_utf8_scalar(static_cast<CodePoint>(ncr));
                }
                pos += static_cast<std::size_t>(ncr_found);
            }
            else
            {
                output.push_back(current);
            }
        }
        else if (current == '&' && std::isalpha(cursor[1])) // see html-spec.txt 3.2.1
        {
            int              entity_found = 0;
            std::string_view entity_replacement;
            output_prep(output);
            for (const NamedEntity &entity : s_named_entities)
            {
                const int n = static_cast<int>(entity.name.size());
                if (named_entity_matches(cursor + 1, entity.name))
                {
                    char det = cursor[n + 1];
                    if (det == ';')
                    {
                        entity_found = n + 1;
                    }
                    else if (!(det == '-' || std::isalnum(static_cast<unsigned char>(det)))) // see html-spec.txt 3.2.1
                    {
                        entity_found = n;
                    }
                }
                if (entity_found)
                {
                    entity_replacement = entity.replacement;
                    break;
                }
            }
            if (entity_found)
            {
                output += entity_replacement;
                pos += static_cast<std::size_t>(entity_found);
            }
            else
            {
                output.push_back(current);
            }
            flags |= HF_NL_OK | HF_P_OK | HF_SPACE_OK;
        }
        else if (at_utf8_grey_space(cursor_text) && !(flags & HF_IN_PRE))
        {
            // We don't want to call output_prep() here.
            if (current == ' ' || (flags & HF_SPACE_OK))
            {
                flags &= ~HF_SPACE_OK;
                output.push_back(' ');
            }
            // In non-PRE mode spaces should be collapsed
            while (true)
            {
                const int w = static_cast<int>(decode_utf8_scalar(text_view.substr(pos)).byte_count);
                if (w == 0)
                {
                    break;
                }
                const std::size_t next_pos = pos + static_cast<std::size_t>(w);
                if (next_pos >= text_view.size())
                {
                    break;
                }
                const std::string_view next_text = text_view.substr(next_pos);
                if (!at_utf8_grey_space(next_text))
                {
                    break;
                }
                pos = next_pos;
            }
        }
        else if (current == '\n') // Handle the HF_IN_PRE case
        {
            output_prep(output);
            flags |= HF_NL_OK;
            do_newline(output, HF_NL_OK);
        }
        else
        {
            const int w = static_cast<int>(decode_utf8_scalar(cursor_text).byte_count);
            output_prep(output);
            output.append(cursor, static_cast<std::size_t>(w));
            pos += static_cast<std::size_t>(w - 1);
            flags |= HF_NL_OK | HF_P_OK | HF_SPACE_OK;
        }

        wrap_output(output);
    }
}

std::string HtmlRenderer::filter(std::string_view f, std::string_view prefix, int base_offset)
{
    std::string output{prefix};
    output.reserve(prefix.size() + f.size() + LINE_BUF_LEN);

    if (line_start >= base_offset)
    {
        line_start -= base_offset;
    }
    else
    {
        line_start = 0;
    }

    filter_into(output, f);
    line_start += base_offset;
    return output;
}

void HtmlRenderer::tag_action(std::string &output, std::string_view word, bool opening_tag)
{
    int                     j;
    int                     tnum;
    int                     itype;
    int                     cnt;
    int                     num;
    char                    ch;
    bool                    match = false;
    std::vector<HtmlBlock> &blks = blocks;

    const std::size_t      tag_end = word.find(' ');
    const std::string_view tag_name = word.substr(0, tag_end);

    if (tag_name.empty() || !std::isalpha(static_cast<unsigned char>(tag_name.front())))
    {
        return;
    }
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(tag_name.front())));
    for (tnum = 0; tnum < LAST_TAG && s_tag_attr[tnum].name.front() != ch; tnum++)
    {
    }
    for (; tnum < LAST_TAG && s_tag_attr[tnum].name.front() == ch; tnum++)
    {
        if (string_case_equal(tag_name, s_tag_attr[tnum].name))
        {
            match = true;
            break;
        }
    }
    if (!match)
    {
        return;
    }

    if (!opening_tag && !(s_tag_attr[tnum].flags & (TF_BLOCK | TF_HAS_CLOSE)))
    {
        return;
    }

    if (flags & HF_IN_HIDING && (opening_tag || blks.empty() || tnum != blks.back().tag_num))
    {
        return;
    }

    if (s_tag_attr[tnum].flags & TF_BR)
    {
        flags |= HF_NL_OK;
    }

    if (opening_tag)
    {
        if (s_tag_attr[tnum].flags & TF_NL)
        {
            output_prep(output);
            do_newline(output, HF_NL_OK);
        }
        if ((num = s_tag_attr[tnum].flags & (TF_P | TF_LIST)) == TF_P //
            || (num == (TF_P | TF_LIST) && !(flags & HF_COMPACT)))
        {
            output_prep(output);
            do_newline(output, HF_P_OK);
        }
        if (s_tag_attr[tnum].flags & TF_SPACE)
        {
            if (flags & HF_SPACE_OK)
            {
                flags &= ~HF_SPACE_OK;
                output.push_back(' ');
            }
        }
        if (s_tag_attr[tnum].flags & TF_TAB)
        {
            if (flags & HF_NL_OK)
            {
                flags &= ~HF_SPACE_OK;
                output.push_back('\t');
            }
        }

        if (s_tag_attr[tnum].flags & TF_BLOCK)
        {
            blks.push_back({tnum, 0, 0});
            j = size_cast<int>(blks) - 1;

            if (s_tag_attr[tnum].flags & TF_LIST)
            {
                flags |= HF_COMPACT;
            }
            else
            {
                flags &= ~HF_COMPACT;
            }
        }
        else
        {
            j = size_cast<int>(blks) - 1;
        }

        if ((s_tag_attr[tnum].flags & (TF_BLOCK | TF_HIDE)) == (TF_BLOCK | TF_HIDE))
        {
            flags |= HF_IN_HIDING;
        }

        switch (tnum)
        {
        case TAG_BLOCKQUOTE:
        {
            const std::string_view type_attr = find_attr(word, "type");
            const std::string_view style_attr = find_attr(word, "style");
            if ((type_attr.size() >= 4 && string_case_equal(type_attr.substr(0, 4), "cite")) ||
                (style_attr.size() >= 12 && string_case_equal(style_attr.substr(0, 12), "border-left:")))
            {
                blks[j].indent = '>';
            }
            else
            {
                blks[j].indent = ' ';
            }
            break;
        }

        case TAG_HR:
            output_prep(output);
            output += "--";
            flags |= HF_NL_OK;
            do_newline(output, HF_NL_OK);
            break;

        case TAG_IMG:
            output_prep(output);
            if (flags & HF_SPACE_OK)
            {
                output.push_back(' ');
            }
            output += "[Image] ";
            flags &= ~HF_SPACE_OK;
            break;

        case TAG_OL:
        {
            itype = 4;
            const std::string_view type_attr = find_attr(word, "type");
            if (!type_attr.empty())
            {
                switch (type_attr.front())
                {
                case 'a':
                    itype = 5;
                    break;
                case 'A':
                    itype = 6;
                    break;
                case 'i':
                    itype = 7;
                    break;
                case 'I':
                    itype = 8;
                    break;
                default:
                    itype = 4;
                    break;
                }
            }
            blks[j].indent = itype;
            break;
        }

        case TAG_UL:
        {
            itype = 1;
            const std::string_view type_attr = find_attr(word, "type");
            if (!type_attr.empty())
            {
                switch (type_attr.front())
                {
                case 'd':
                case 'D':
                    itype = 1;
                    break;
                case 'c':
                case 'C':
                    itype = 2;
                    break;
                case 's':
                case 'S':
                    itype = 3;
                    break;
                }
            }
            else
            {
                for (const HtmlBlock &block : blks)
                {
                    if (block.indent && block.indent < ' ')
                    {
                        if (++itype == 3)
                        {
                            break;
                        }
                    }
                }
            }
            blks[j].indent = itype;
            break;
        }

        case TAG_LI:
            output_prep(output);
            ch = j < 0 ? ' ' : blks[j].indent;
            switch (ch)
            {
            case 1:
            case 2:
            case 3:
                output[output.size() - 2] = "*o+"[ch - 1];
                break;

            case 4:
                output.replace(output.size() - 4, 4, fmt::format("{:2}. ", ++blks[j].count));
                break;

            case 5:
            case 6:
                cnt = blks[j].count++;
                if (cnt >= 26 * 26)
                {
                    cnt = 0;
                    blks[j].count = 0;
                }
                if (cnt >= 26)
                {
                    output[output.size() - 4] = static_cast<char>(s_letters[ch - 5] + cnt / 26 - 1);
                }
                output[output.size() - 3] = static_cast<char>(s_letters[ch - 5] + cnt % 26);
                output[output.size() - 2] = '.';
                break;

            case 7:
            case 8:
            {
                std::string marker = roman_numeral(++blks[j].count, ch == 7 ? "mdclxvi" : "MDCLXVI");
                if (marker.size() < 4)
                {
                    marker.insert(0, 4 - marker.size(), ' ');
                }
                marker += ". ";
                output.replace(output.size() - 6, 6, marker);
                break;
            }

            default:
                output += "* ";
                break;
            }
            flags |= HF_NL_OK | HF_P_OK;
            break;

        case TAG_PRE:
            flags |= HF_IN_PRE;
            word_wrap = word_wrap_in_pre;
            break;
        }
    }
    else
    {
        if (s_tag_attr[tnum].flags & TF_BLOCK)
        {
            for (j = size_cast<int>(blks); j--;)
            {
                if (blks[j].tag_num == tnum)
                {
                    for (int i = size_cast<int>(blks); --i > j;)
                    {
                        tag_action(output, s_tag_attr[blks[i].tag_num].name, CLOSING_TAG);
                    }
                    blks.resize(j);
                    break;
                }
            }
            flags &= ~HF_IN_HIDING;
            while (j-- > 0)
            {
                if (s_tag_attr[blks[j].tag_num].flags & TF_HIDE)
                {
                    flags |= HF_IN_HIDING;
                    break;
                }
            }
        }

        j = size_cast<int>(blks) - 1;
        if (j >= 0 && s_tag_attr[blks[j].tag_num].flags & TF_LIST)
        {
            flags |= HF_COMPACT;
        }
        else
        {
            flags &= ~HF_COMPACT;
        }

        if (s_tag_attr[tnum].flags & TF_NL && flags & HF_NL_OK)
        {
            flags |= HF_QUEUED_NL;
            flags &= ~HF_SPACE_OK;
        }
        if ((num = s_tag_attr[tnum].flags & (TF_P | TF_LIST)) == TF_P //
            || (num == (TF_P | TF_LIST) && !(flags & HF_COMPACT)))
        {
            if (flags & HF_P_OK)
            {
                flags |= HF_QUEUED_P;
                flags &= ~HF_SPACE_OK;
            }
        }

        switch (tnum)
        {
        case TAG_PRE:
            flags &= ~HF_IN_PRE;
            word_wrap = normal_word_wrap;
            break;
        }
    }

#ifdef DEBUGGING
    fmt::print("{:>{}} % -> ", "", 4 + 25);
    if (flags == 0)
        fmt::print("0 ");
    if (flags & HF_IN_TAG)
        fmt::print("HF_IN_TAG ");
    if (flags & HF_IN_COMMENT)
        fmt::print("HF_IN_COMMENT ");
    if (flags & HF_IN_HIDING)
        fmt::print("HF_IN_HIDING ");
    if (flags & HF_IN_PRE)
        fmt::print("HF_IN_PRE ");
    if (flags & HF_IN_DQUOTE)
        fmt::print("HF_IN_DQUOTE ");
    if (flags & HF_IN_SQUOTE)
        fmt::print("HF_IN_SQUOTE ");
    if (flags & HF_QUEUED_P)
        fmt::print("HF_QUEUED_P ");
    if (flags & HF_P_OK)
        fmt::print("HF_P_OK ");
    if (flags & HF_QUEUED_NL)
        fmt::print("HF_QUEUED_NL ");
    if (flags & HF_NL_OK)
        fmt::print("HF_NL_OK ");
    if (flags & HF_NEED_INDENT)
        fmt::print("HF_NEED_INDENT ");
    if (flags & HF_SPACE_OK)
        fmt::print("HF_SPACE_OK ");
    if (flags & HF_COMPACT)
        fmt::print("HF_COMPACT ");
    fmt::print("\n");
#endif
}

void HtmlRenderer::output_prep(std::string &output)
{
    if (flags & HF_QUEUED_P)
    {
        flags &= ~HF_QUEUED_P;
        do_newline(output, HF_P_OK);
    }
    if (flags & HF_QUEUED_NL)
    {
        flags &= ~HF_QUEUED_NL;
        do_newline(output, HF_NL_OK);
    }
    append_indent(output);
}

void HtmlRenderer::do_newline(std::string &output, HtmlFlags flag)
{
    if (flags & flag)
    {
        flags &= ~(flag | HF_SPACE_OK);
        append_indent(output);
        output.push_back('\n');
        line_start = static_cast<int>(output.size());
        flags |= HF_NEED_INDENT;
    }
}

void HtmlRenderer::wrap_output(std::string &output)
{
    if (!word_wrap)
    {
        return;
    }

    const std::size_t line_start = static_cast<std::size_t>(this->line_start);
    const std::size_t cols = static_cast<std::size_t>(g_tc_COLS);
    if (line_start >= output.size() || output.size() - line_start <= cols)
    {
        return;
    }

    std::size_t wrap_pos = line_start + static_cast<std::size_t>(word_wrap);
    while (wrap_pos > line_start && !is_hor_space(output[wrap_pos]))
    {
        wrap_pos--;
    }
    if (wrap_pos == line_start)
    {
        wrap_pos = line_start + static_cast<std::size_t>(word_wrap);
        while (wrap_pos - line_start <= cols && wrap_pos < output.size() && !is_hor_space(output[wrap_pos]))
        {
            wrap_pos++;
        }
        if (wrap_pos - line_start > cols || wrap_pos >= output.size())
        {
            this->line_start += g_tc_COLS;
            return;
        }
    }

    const HtmlFlags flag_save = flags;
    flags &= ~HF_SPACE_OK;
    output[wrap_pos] = '\n';
    const std::size_t new_line_start = wrap_pos + 1;
    this->line_start = static_cast<int>(new_line_start);
    flags |= HF_NEED_INDENT;

    std::string indent;
    append_indent(indent);

    std::size_t content_pos = new_line_start;
    while (content_pos < output.size() && is_hor_space(output[content_pos]))
    {
        content_pos++;
    }
    output.replace(new_line_start, content_pos - new_line_start, indent);
    flags = flag_save;
}

int HtmlRenderer::append_indent(std::string &output)
{
    int spaces;
    int len = 0;

    if (!(flags & HF_NEED_INDENT))
    {
        return len;
    }

    flags &= ~HF_NEED_INDENT;

    const std::vector<HtmlBlock> &blks = blocks;
    for (const HtmlBlock &block : blks)
    {
        int ch = block.indent;
        if (ch != 0)
        {
            switch (ch)
            {
            case '>':
                spaces = 1;
                break;

            case ' ':
                spaces = 3;
                break;

            case 7:
            case 8:
                ch = ' ';
                spaces = 5;
                break;

            default:
                ch = ' ';
                spaces = 3;
                break;
            }
            len += spaces + 1;
            if (len > 64)
            {
                len -= spaces + 1;
                break;
            }
            output.push_back(static_cast<char>(ch));
            while (spaces--)
            {
                output.push_back(' ');
            }
        }
    }

    return len;
}
