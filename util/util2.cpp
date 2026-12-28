/* util2.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <util/util2.h>

#include <config/common.h>
#include <config/get_user_info.h>
#include <config/string_case_compare.h>
#include <tool/util3.h>
#include <trn/util.h>
#include <util/env.h>

#include <fmt/format.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <system_error>

namespace fs = std::filesystem;

static bool char_equal_ignore_case(char left, char right)
{
    return string_case_equal(std::string_view{&left, 1}, std::string_view{&right, 1});
}

// expand filename via %, ~, and $ interpretation

std::string file_exp(std::string_view text)
{
    std::string            filename = do_interp(text);
    const std::string_view expanded{filename};
    if (!expanded.empty() && expanded.front() == '~') // does destination start with ~?
    {
        const std::string_view tilde_text = expanded.substr(1);
        if (tilde_text.empty() || tilde_text.front() == '/')
        {
            filename.replace(0, 1, g_home_dir);
        }
        else if (tilde_text.front() == '~' && (tilde_text.size() == 1 || tilde_text[1] == '/'))
        {
            // Preserve legacy no-op handling for ~~ expansion.
        }
        else
        {
#ifdef TILDE_NAME
            const std::string_view::const_iterator suffix =
                std::find_if(tilde_text.begin(), tilde_text.end(),
                             [](char ch) { return !std::isalnum(static_cast<unsigned char>(ch)); });
            const std::size_t      name_length = static_cast<std::size_t>(suffix - tilde_text.begin());
            const std::string_view login_name = tilde_text.substr(0, name_length);
            const fs::path         home = get_user_info(login_name).home;
            if (home.empty())
            {
                fmt::print("{} is an unknown user. Using default.\n", login_name);
                return {};
            }
            try
            {
                std::string result = home.string();
                result.append(tilde_text.substr(name_length));
                return result;
            }
            catch (const std::system_error &)
            {
                return {};
            }
#else // !TILDENAME
            if (g_verbose)
            {
                fmt::print("~loginname not implemented.\n");
            }
            else
            {
                fmt::print("~login not impl.\n");
            }
#endif
        }
    }
    else if (!expanded.empty() && expanded.front() == '$')
    { // starts with some env variable?
        std::string env_pattern{"%"};
        if (expanded.size() > 1 && expanded[1] == '{')
        {
            env_pattern.append(expanded.substr(2));
        }
        else
        {
            env_pattern += '{';
            const std::string_view::const_iterator suffix =
                std::find_if(expanded.begin() + 1, expanded.end(),
                             [](char ch) { return !std::isalnum(static_cast<unsigned char>(ch)); });
            env_pattern.append(expanded.begin() + 1, suffix);
            // skip over token
            env_pattern += '}';
            env_pattern.append(suffix, expanded.end());
        }
        // this might do some extra '%'s, but that's how the Mercedes Benz
        filename = do_interp(env_pattern);
    }
    return filename;
}

bool in_string(std::string_view haystack, std::string_view needle, bool case_matters)
{
    if (needle.empty())
    {
        return !haystack.empty();
    }
    if (case_matters)
    {
        return haystack.find(needle) != std::string_view::npos;
    }

    const std::string_view::const_iterator match =
        std::search(haystack.begin(), haystack.end(), needle.begin(), needle.end(), char_equal_ignore_case);
    return match != haystack.end();
}

AuthCredentials read_auth_file(const fs::path &file)
{
    if (file.empty())
    {
        return {};
    }

    AuthCredentials result;
    std::ifstream   fp{file};
    if (fp)
    {
        std::getline(fp, result.user);
        std::getline(fp, result.password);
    }
    return result;
}
