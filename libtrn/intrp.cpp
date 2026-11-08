/* intrp.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/intrp.h>

#include "intrp-private.h"

#include <config/common.h>
#include <config/env.h>
#include <config/pipe_io.h>
#include <config/user_id.h>
#include <trn/artio.h>
#include <trn/artsrch.h>
#include <trn/bits.h>
#include <trn/cache.h>
#include <trn/CompiledRegex.h>
#include <trn/datasrc.h>
#include <trn/final.h>
#include <trn/head.h>
#include <trn/init.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/nntp.h>
#include <trn/respond.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/string-algos.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>

#include <fmt/format.h>
#include <fmt/printf.h>

#ifdef HAS_UNAME
#include <sys/utsname.h>
struct utsname utsn;
#endif

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace fs = std::filesystem;

std::string g_orig_dir;    // cwd when rn invoked
std::string g_host_name;   // host name to match local postings
std::string g_head_name;

#ifdef HAS_NEWS_ADMIN
const std::string g_news_admin{NEWS_ADMIN}; // news administrator
int               g_news_uid{};
#endif


InterpolationContext              g_interp;

std::string host_match_name(std::string_view host_name, int segments)
{
    std::string result{host_name};
    if (segments == 0)
    {
        return result;
    }

    int         words = segments < 2 ? 2 : segments;
    std::size_t suffix_start = result.size();
    while (words != 0 && suffix_start != 0U)
    {
        suffix_start--;
        if (result[suffix_start] == '.')
        {
            words--;
        }
    }
    if (suffix_start < result.size() && result[suffix_start] == '.')
    {
        suffix_start++;
    }
    result.erase(0, suffix_start);
    return result;
}

void interp_init()
{
    g_interp.init();

    // get environmental stuff

#ifdef HAS_NEWS_ADMIN
    {
#ifdef HAS_GETPWENT
        struct passwd* pwd = getpwnam(NEWS_ADMIN);

        if (pwd != nullptr)
        {
            g_news_uid = pwd->pw_uid;
        }
#else
#ifdef TILDENAME
        (void) file_exp(std::string{"~"} + NEWS_ADMIN);
#else
        ... "Define either HAS_GETPWENT or TILDENAME to get NEWS_ADMIN"
#endif  // TILDENAME
#endif  // HAS_GETPWENT
    }

    // if this is the news admin then load his UID into g_news_uid

    if (!g_login_name.empty())
        g_news_uid = getuid();
#endif

    if (g_check_flag)             // that getwd below takes ~1/3 sec.
    {
        return;                  // and we do not need it for -c
    }
    g_orig_dir = trn_getwd();     // find working directory name

    // name of header file (%h)

    g_head_name = file_exp(HEADNAME);

    g_host_name = host_match_name(g_p_host_name, POSTING_HOST_MATCH_SEGMENTS);
}

void interp_final()
{
    g_head_name.clear();
    g_host_name.clear();
    g_orig_dir.clear();
}

// skip interpolations

std::size_t skip_interp(std::string_view pattern, std::string_view stoppers)
{
    const std::string_view start{pattern};

    skip_interp_cursor(pattern, stoppers);
    return start.size() - pattern.size();
}

std::string do_interp(std::string_view pattern)
{
    std::string_view cursor{pattern};
    return g_interp.do_interp(cursor, {}, {});
}

std::string interp_search(std::string_view pattern, std::string_view cmd)
{
    std::string_view cursor{pattern};
    return g_interp.do_interp(cursor, {}, cmd);
}

/// @brief Converts an escape sequence in a pattern to its corresponding character.
///
/// This function processes one escape sequence in the input pattern, such as
/// '\n', '\t', octal, or hexadecimal escapes.
///
/// @param pattern Input pattern cursor, advanced past the consumed escape.
/// @return The decoded character.
///
char interp_backslash(std::string_view &pattern)
{
    if (pattern.empty() || pattern.front() == '\0')
    {
        return '\\';
    }
    if (pattern.front() >= '0' && pattern.front() <= '7')
    {
        int i = 0;
        while (i < 01000 && !pattern.empty() && pattern.front() >= '0' && pattern.front() <= '7')
        {
            i <<= 3;
            i += pattern.front() - '0';
            pattern.remove_prefix(1);
        }
        return static_cast<char>(i & 0377);
    }
    const char escaped = pattern.front();
    pattern.remove_prefix(1);
    switch (escaped)
    {
    case 'a':
        return '\a';

    case 'b':
        return '\b';

    case 'f':
        return '\f';

    case 'n':
        return '\n';

    case 'r':
        return '\r';

    case 't':
        return '\t';

    case 'v':
        return '\v';

    case 'x':
        if (!pattern.empty() && std::isxdigit(static_cast<unsigned char>(pattern.front())))
        {
            int i = 0;
            while (i < 01000 && !pattern.empty() && std::isxdigit(static_cast<unsigned char>(pattern.front())))
            {
                const unsigned char ch = static_cast<unsigned char>(pattern.front());
                i <<= 4;
                i += std::isdigit(ch) ? ch - '0' : std::toupper(ch) - 'A' + 10;
                pattern.remove_prefix(1);
            }
            return static_cast<char>(i & 0377);
        }
        return escaped;

    default:
        return escaped;
    }
}

// normalize a references line

std::string normalize_refs(std::string_view refs)
{
    std::string normalized;

    normalized.reserve(refs.size());
    for (std::size_t pos = 0; pos < refs.size() && refs[pos] != '\0';)
    {
        if (refs[pos] == '<')
        {
            while (pos < refs.size() && refs[pos] != '\0')
            {
                const char ch = refs[pos++];
                normalized.push_back(ch);
                if (ch == '>')
                {
                    break;
                }
            }
            while (pos < refs.size() && (is_hor_space(refs[pos]) || refs[pos] == '\n' || refs[pos] == ','))
            {
                pos++;
            }
            // Preserve the old in-place compactor's source/output offset test.
            if (pos != normalized.size())
            {
                normalized.push_back(' ');
            }
        }
        else
        {
            pos++;
        }
    }
    if (!normalized.empty() && normalized.back() == ' ')
    {
        normalized.pop_back();
    }
    return normalized;
}
