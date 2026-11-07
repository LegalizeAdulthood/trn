/* search.cpp
 */

// string search routines

// Copyright (c) 1981,1980 James Gosling
// Copyright (c) 2026, Richard Thomson

// Modified Aug. 12, 1981 by Tom London to include regular expressions
// as in ed.  RE stuff hacked over by jag to correct a few major problems,
// mainly dealing with searching within the buffer rather than copying
// each line to a separate array.  Newlines can now appear in RE's
//
// Ripped to shreds and glued back together to make a search package,
// July 6, 1984, by Larry Wall. (If it doesn't work, it's probably my fault.)
// Changes include:
//      Buffer, window, and mlisp stuff gone.
//      Translation tables reduced to 1 table.
//      Expression buffer is now dynamically allocated.
//      Character classes now implemented with a bitmap.
// Modified by David Canzi, Apr 1997:
//      Check bounds on alternatives array.
//      Correct spurious matching, eg. /: re: .*\bfoo/ matched ": re: bar".
//

#include <trn/search.h>

#include "regex-bytecode.h"

#include <config/common.h>
#include <trn/RegexTranslation.h>

#include <fmt/format.h>

#include <cctype>
#include <cstdio>
#include <string>

static bool cclass(const char *set, int c, int af)
{
    c &= 0177;
    if (set[c >> 3] & 1 << (c & 7))
    {
        return af;
    }
    return !af;
}

void search_init()
{
}

std::size_t RegexExecution::find(std::string_view text)
{
    Uchar *trt = translation.trans;

    if (regex.m_exp_buf.empty())
    {
        return std::string_view::npos;
    }

    regex.m_bracket_str = text;
    const char *p1 = regex.m_bracket_str.c_str();
    if (regex.m_num_brackets) // any brackets?
    {
        regex.m_bracket_start_offsets.fill(std::string::npos);
        regex.m_bracket_end_offsets.fill(std::string::npos);
    }
    translation.init();
    translation.case_fold(regex.m_do_folding); // make sure table is correct
    first_character = p1;                      // for ^ tests
    const char *expression = regex.m_exp_buf.data();
    if (expression[0] == CCHR && regex.m_alternatives[1] == std::string::npos)
    {
        int c = trt[*(Uchar *) (expression + 1)]; // fast check for first char
        do
        {
            if (trt[*(Uchar *) p1] == c && advance(p1, expression))
            {
                return static_cast<std::size_t>(p1 - regex.m_bracket_str.data());
            }
            p1++;
        } while (*p1 && !err);
        if (err)
        {
            err = 0;
        }
        return std::string_view::npos;
    }
    do // regular algorithm
    {
        std::size_t alt_index = 0;
        while (regex.m_alternatives[alt_index] != std::string::npos)
        {
            if (advance(p1, expression + regex.m_alternatives[alt_index++]))
            {
                return static_cast<std::size_t>(p1 - regex.m_bracket_str.data());
            }
        }
        p1++;
    } while (*p1 && !err);
    if (err)
    {
        err = 0;
    }
    return std::string_view::npos;
}

// advance the match of the regular expression starting at ep along the
// string lp, simulates an NDFSA
bool RegexExecution::advance(const char *lp, const char *ep)
{
    const char* curlp;
    Uchar         *trt = translation.trans;
    int i;
    std::ptrdiff_t length{};

    while (*lp || (*ep & (STAR | META_NULL)))
    {
        switch (*ep++)
        {
        case CCHR:
            if (trt[*(Uchar*)ep++] != trt[*(Uchar*)lp])
            {
                return false;
            }
            lp++;
            continue;

        case CDOT:
            if (*lp == '\n')
            {
                return false;
            }
            lp++;
            continue;

        case CDOL:
            if (!*lp || *lp == '\n')
            {
                continue;
            }
            return false;

        case CIRC:
            if (lp == first_character || lp[-1] == '\n')
            {
                continue;
            }
            return false;

        case WORD:
            if (std::isalnum(*lp))
            {
                lp++;
                continue;
            }
            return false;

        case NWORD:
            if (!std::isalnum(*lp))
            {
                lp++;
                continue;
            }
            return false;

        case WBOUND:
            if ((lp == first_character || !std::isalnum(lp[-1])) != (!*lp || !std::isalnum(*lp)))
            {
                continue;
            }
            return false;

        case NWBOUND:
            if ((lp == first_character || !std::isalnum(lp[-1])) == (!*lp || !std::isalnum(*lp)))
            {
                continue;
            }
            return false;

        case CEND:
            return true;

        case CCL:
            if (cclass(ep, *lp, 1))
            {
                ep += BMAPSIZ;
                lp++;
                continue;
            }
            return false;

        case NCCL:
            if (cclass(ep, *lp, 0))
            {
                ep += BMAPSIZ;
                lp++;
                continue;
            }
            return false;

        case CBRA:
            regex.m_bracket_start_offsets[static_cast<unsigned char>(*ep++)] =
                static_cast<std::size_t>(lp - regex.m_bracket_str.data());
            continue;

        case CKET:
            i = *ep++;
            regex.m_bracket_end_offsets[i] = static_cast<std::size_t>(lp - regex.m_bracket_str.data());
            regex.m_bracket_end_offsets[0] = regex.m_bracket_end_offsets[i];
            regex.m_bracket_start_offsets[0] = regex.m_bracket_start_offsets[i];
            continue;

        case CBACK:
            i = *ep++;
            if (regex.m_bracket_end_offsets[i] == std::string::npos)
            {
                fmt::print("bad braces\n");
                err = true;
                return false;
            }
            length = static_cast<std::ptrdiff_t>(regex.get_bracket(i).size());
            if (regex.back_ref(i, lp))
            {
                lp += length;
                continue;
            }
            return false;

        case CBACK | STAR:
            i = *ep++;
            if (regex.m_bracket_end_offsets[i] == std::string::npos)
            {
                fmt::print("bad braces\n");
                err = true;
                return false;
            }
            length = static_cast<std::ptrdiff_t>(regex.get_bracket(i).size());
            curlp = lp;
            while (regex.back_ref(i, lp))
            {
                lp += length;
            }
            while (lp >= curlp)
            {
                if (advance(lp, ep))
                {
                    return true;
                }
                lp -= length;
            }
            continue;

        case CDOT | STAR:
            curlp = lp;
            while (*lp++ && lp[-1] != '\n')
            {
            }
            goto star;

        case WORD | STAR:
            curlp = lp;
            while (*lp++ && std::isalnum(lp[-1]))
            {
            }
            goto star;

        case NWORD | STAR:
            curlp = lp;
            while (*lp++ && !std::isalnum(lp[-1]))
            {
            }
            goto star;

        case CCHR | STAR:
            curlp = lp;
            while (*lp++ && trt[*(Uchar *) (lp - 1)] == trt[*(Uchar *) ep])
            {
            }
            ep++;
            goto star;

        case CCL | STAR:
        case NCCL | STAR:
            curlp = lp;
            while (*lp++ && cclass(ep, lp[-1], ep[-1] == (CCL | STAR)))
            {
            }
            ep += BMAPSIZ;
            goto star;

star:
            do
            {
                lp--;
                if (advance(lp, ep))
                {
                    return true;
                }
            } while (lp > curlp);
            return false;

        default:
            fmt::print("Badly compiled pattern\n");
            err = true;
            return false;
        }
    }
    return false;
}
