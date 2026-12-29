/* CompiledRegex.cpp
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

#include <trn/CompiledRegex.h>

#include <internal/regex-bytecode.h>

#include <trn/RegexExecution.h>

#include <cctype>
#include <string>

void CompiledRegex::init_compex()
{
    // the following must start off zeroed
    m_exp_buf.clear();
    m_alternatives.fill(std::string::npos);
    m_bracket_str.clear();
    m_bracket_start_offsets.fill(std::string::npos);
    m_bracket_end_offsets.fill(std::string::npos);
}

void CompiledRegex::free_compex()
{
    m_exp_buf.clear();
    m_exp_buf.shrink_to_fit();
    m_alternatives.fill(std::string::npos);
    m_bracket_str.clear();
}

std::string_view CompiledRegex::get_bracket(int n) const
{
    if (!has_brackets() || n < 0 || n > m_num_brackets || m_bracket_start_offsets[n] == std::string::npos ||
        m_bracket_end_offsets[n] == std::string::npos || m_bracket_end_offsets[n] < m_bracket_start_offsets[n])
    {
        return {};
    }

    return {m_bracket_str.data() + m_bracket_start_offsets[n], m_bracket_end_offsets[n] - m_bracket_start_offsets[n]};
}

bool CompiledRegex::has_brackets() const
{
    return m_num_brackets != 0;
}

// Compile the given regular expression into a [secret] internal format
//
std::string_view CompiledRegex::compile(std::string_view pattern, bool re, bool fold)
{
    std::array<char, NBRA>      bracket;
    std::size_t                 alt_index = 0;
    std::string_view            retmes = "Badly formed search string";
    std::string_view::size_type pattern_pos{};
    const auto                  next_pattern_char = [&pattern, &pattern_pos]()
    {
        if (pattern_pos == pattern.size())
        {
            return 0;
        }
        return static_cast<int>(static_cast<unsigned char>(pattern[pattern_pos++]));
    };
    const auto peek_pattern_char = [&pattern, &pattern_pos](std::string_view::size_type offset = 0)
    {
        if (offset >= pattern.size() - pattern_pos)
        {
            return 0;
        }
        return static_cast<int>(static_cast<unsigned char>(pattern[pattern_pos + offset]));
    };

    m_do_folding = fold;
    if (m_exp_buf.empty())
    {
        m_exp_buf.resize(84);
    }
    const auto bytecode_limit = [this]() { return m_exp_buf.size() - 4; };
    const auto bytecode_offset = [this](const char *ptr) { return static_cast<std::size_t>(ptr - m_exp_buf.data()); };
    char      *ep = m_exp_buf.data();               // point at expression buffer
    m_alternatives[alt_index++] = 0;                // first alternative starts here
    char *bracketp = bracket.data();                // first bracket goes here
    if (pattern.empty() || pattern.front() == '\0') // nothing to compile?
    {
        if (*ep == 0) // nothing there yet?
        {
            return "Null search string";
        }
        return {}; // just keep old expression
    }
    m_alternatives.fill(std::string::npos);
    alt_index = 0;
    m_alternatives[alt_index++] = 0; // first alternative starts here
    m_num_brackets = 0;              // no brackets yet
    char *lastep = nullptr;
    while (true)
    {
        if (bytecode_offset(ep) + 4 >= bytecode_limit())
        {
            ep = grow_eb(ep);
        }
        int c = next_pattern_char(); // fetch next char of pattern
        if (c == 0)                  // end of pattern?
        {
            if (bracketp != bracket.data()) // balanced brackets?
            {
                retmes = "Unbalanced parens";
                goto cerror;
            }
            *ep++ = CEND;                                  // terminate expression
            m_alternatives[alt_index] = std::string::npos; // terminal alternative list
            return {};                                     // return success
        }
        if (c != '*')
        {
            lastep = ep;
        }
        if (!re) // just a normal search string?
        {
            *ep++ = CCHR; // everything is a normal char
            *ep++ = c;
        }
        else // it is a regular expression
        {
            switch (c)
            {
            case '\\': // meta something
                switch (c = next_pattern_char())
                {
                case '(':
                    if (m_num_brackets >= NBRA)
                    {
                        retmes = "Too many parens";
                        goto cerror;
                    }
                    *bracketp++ = static_cast<char>(++m_num_brackets);
                    *ep++ = CBRA;
                    *ep++ = static_cast<char>(m_num_brackets);
                    break;

                case '|':
                    if (bracketp > bracket.data())
                    {
                        retmes = "No \\| in parens"; // Alas!
                        goto cerror;
                    }
                    *ep++ = CEND;
                    m_alternatives[alt_index++] = bytecode_offset(ep);
                    if (alt_index > NALTS)
                    {
                        retmes = "Too many alternatives in reg ex";
                        goto cerror;
                    }
                    break;

                case ')':
                    if (bracketp <= bracket.data())
                    {
                        retmes = "Unmatched right paren";
                        goto cerror;
                    }
                    *ep++ = CKET;
                    *ep++ = *--bracketp;
                    break;

                case 'w':
                    *ep++ = WORD;
                    break;

                case 'W':
                    *ep++ = NWORD;
                    break;

                case 'b':
                    *ep++ = WBOUND;
                    break;

                case 'B':
                    *ep++ = NWBOUND;
                    break;

                case '0':
                case '1':
                case '2':
                case '3':
                case '4':
                case '5':
                case '6':
                case '7':
                case '8':
                case '9':
                    *ep++ = CBACK;
                    *ep++ = c - '0';
                    break;

                default:
                    *ep++ = CCHR;
                    if (c == '\0')
                    {
                        goto cerror;
                    }
                    *ep++ = c;
                    break;
                }
                break;

            case '.':
                *ep++ = CDOT;
                continue;

            case '*':
                if (lastep == nullptr || *lastep == CBRA || *lastep == CKET //
                    || *lastep == CIRC                                      //
                    || (*lastep & STAR) || *lastep > NWORD)
                {
                    goto defchar;
                }
                *lastep |= STAR;
                continue;

            case '^':
                if (ep != m_exp_buf.data() && ep[-1] != CEND)
                {
                    goto defchar;
                }
                *ep++ = CIRC;
                continue;

            case '$':
                if (peek_pattern_char() != 0 //
                    && (peek_pattern_char() != '\\' || peek_pattern_char(1) != '|'))
                {
                    goto defchar;
                }
                *ep++ = CDOL;
                continue;

            case '[': // character class
            {
                if (bytecode_offset(ep) >= bytecode_limit() - BMAPSIZ)
                {
                    ep = grow_eb(ep); // reserve bitmap
                }

                for (int i = BMAPSIZ; i; --i)
                {
                    ep[i] = 0;
                }

                c = next_pattern_char();
                if (c == '^')
                {
                    c = next_pattern_char();
                    *ep++ = NCCL; // negated
                }
                else
                {
                    *ep++ = CCL; // normal
                }

                int i = 0; // remember oldchar
                do
                {
                    if (c == '\0')
                    {
                        retmes = "Missing ]";
                        goto cerror;
                    }
                    if (peek_pattern_char() == '-')
                    {
                        ++pattern_pos;
                        if (peek_pattern_char() != ']' && peek_pattern_char() != 0)
                        {
                            i = next_pattern_char();
                        }
                        else
                        {
                            i = c;
                        }
                    }
                    else
                    {
                        i = c;
                    }
                    while (c <= i)
                    {
                        ep[c / BITS_PER_BYTE] |= 1 << (c % BITS_PER_BYTE);
                        if (fold && std::isalpha(c))
                        {
                            ep[(c ^ 32) / BITS_PER_BYTE] |= 1 << ((c ^ 32) % BITS_PER_BYTE);
                            // set the other bit too
                        }
                        c++;
                    }
                } while ((c = next_pattern_char()) != ']');
                ep += BMAPSIZ;
                continue;
            }

defchar:
            default:
                *ep++ = CCHR;
                *ep++ = c;
            }
        }
    }
cerror:
    m_exp_buf[0] = 0;
    m_num_brackets = 0;
    return retmes;
}

char *CompiledRegex::grow_eb(char *epp)
{
    const std::size_t offset = static_cast<std::size_t>(epp - m_exp_buf.data());
    m_exp_buf.resize(m_exp_buf.size() + 80);
    return m_exp_buf.data() + offset;
}

bool CompiledRegex::execute(std::string_view text)
{
    return find(text) != std::string_view::npos;
}

std::size_t CompiledRegex::find(std::string_view text)
{
    RegexExecution execution{0, nullptr, *this};
    return execution.find(text);
}

bool CompiledRegex::back_ref(int i, const char *lp)
{
    std::string_view bracket = get_bracket(i);
    for (const char ch : bracket)
    {
        if (*lp == '\0' || ch != *lp)
        {
            return false;
        }
        lp++;
    }
    return true;
}
