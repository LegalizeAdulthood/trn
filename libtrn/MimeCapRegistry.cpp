/* MimeCapRegistry.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/MimeCapRegistry.h>

#include "mime-private.h"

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

static std::string mime_parse_entry_arg(std::string_view &text)
{
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())))
    {
        text.remove_prefix(1);
    }

    std::string result;
    result.reserve(text.size());
    while (!text.empty())
    {
        const char ch = text.front();
        text.remove_prefix(1);
        if (ch == '\\')
        {
            if (text.empty())
            {
                break;
            }
            const char escaped = text.front();
            if (escaped == '%')
            {
                result.push_back('%');
            }
            result.push_back(escaped);
            text.remove_prefix(1);
            continue;
        }
        if (ch == ';')
        {
            break;
        }
        result.push_back(ch);
    }

    while (!text.empty() && (std::isspace(static_cast<unsigned char>(text.front())) || text.front() == ';'))
    {
        text.remove_prefix(1);
    }
    while (!result.empty() && std::isspace(static_cast<unsigned char>(result.back())))
    {
        result.pop_back();
    }
    return result;
}

static std::string mime_parse_entry_value(std::string_view text)
{
    if (text.empty() || text.front() != '"')
    {
        return std::string{text};
    }

    std::string result;
    result.reserve(text.size());
    for (std::size_t pos = 1; pos < text.size(); pos++)
    {
        if (text[pos] == '\\' && pos + 1 < text.size() && text[pos + 1] == '"')
        {
            pos++;
        }
        else if (text[pos] == '"')
        {
            if (pos + 1 != text.size())
            {
                return std::string{text};
            }
            break;
        }
        result.push_back(text[pos]);
    }
    return result;
}

void MimeCapRegistry::set_executor(MimeExecutor executor)
{
    this->executor = std::move(executor);
}

void MimeCapRegistry::init()
{
    executor = do_shell;
    entries.clear();

    std::string mcname = get_env_var("MIMECAPS");
    if (mcname.empty())
    {
        mcname = get_env_var("MAILCAPS", MIMECAP);
    }
    for (std::string_view item : split_path_list(mcname))
    {
        read_mimecap(item);
    }
}

void MimeCapRegistry::final()
{
    entries.clear();
}

void MimeCapRegistry::read_mimecap(std::string_view mcname)
{
    std::ifstream input{file_exp(mcname)};
    if (!input)
    {
        return;
    }

    std::string entry;
    entry.reserve(2048);
    std::string line;
    while (input)
    {
        entry.clear();
        while (std::getline(input, line))
        {
            if (!line.empty() && line.front() == '#')
            {
                continue;
            }
            const bool continued = !input.eof() && !line.empty() && line.back() == '\\';
            if (continued)
            {
                line.pop_back();
            }
            entry += line;
            if (!continued)
            {
                break;
            }
        }

        std::string_view args{entry};
        while (!args.empty() && std::isspace(static_cast<unsigned char>(args.front())))
        {
            args.remove_prefix(1);
        }
        if (args.empty())
        {
            continue;
        }
        std::string content_type = mime_parse_entry_arg(args);
        if (args.empty())
        {
            fmt::print(stderr, "trn: Ignoring invalid mimecap entry: {}\n", entry);
            continue;
        }
        MimeCapEntry &mcp = entries.emplace_back();
        mcp.content_type = std::move(content_type);
        mcp.command = mime_parse_entry_arg(args);
        while (!args.empty())
        {
            std::string       argument = mime_parse_entry_arg(args);
            std::string_view  name{argument};
            std::string_view  value;
            const std::size_t equal = name.find('=');
            const bool        has_value = equal != std::string_view::npos;
            if (has_value)
            {
                value = name.substr(equal + 1);
                while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front())))
                {
                    value.remove_prefix(1);
                }
                name = name.substr(0, equal);
                while (!name.empty() && std::isspace(static_cast<unsigned char>(name.back())))
                {
                    name.remove_suffix(1);
                }
            }
            if (!name.empty())
            {
                if (string_case_equal(name, "needsterminal"))
                {
                    mcp.flags |= MCF_NEEDS_TERMINAL;
                }
                else if (string_case_equal(name, "copiousoutput"))
                {
                    mcp.flags |= MCF_COPIOUS_OUTPUT;
                }
                else if (has_value && string_case_equal(name, "test"))
                {
                    mcp.test_command = mime_parse_entry_value(value);
                }
                else if (has_value && (string_case_equal(name, "description") || string_case_equal(name, "label")))
                {
                    // 'label' is the legacy name for description.
                    mcp.description = mime_parse_entry_value(value);
                }
            }
        }
    }
}

MimeCapEntry *MimeCapRegistry::find(std::string_view contenttype, MimeCapFlags skip_flags)
{
    for (MimeCapEntry &mcp : entries)
    {
        if (!(mcp.flags & skip_flags) //
            && mime_types_match(contenttype, mcp.content_type))
        {
            if (mcp.test_command.empty())
            {
                return &mcp;
            }
            if (exec(mcp.test_command) == 0)
            {
                return &mcp;
            }
        }
    }
    return nullptr;
}

int MimeCapRegistry::exec(std::string_view cmd)
{
    std::string command;
    command.reserve(CMD_BUF_LEN);

    for (std::size_t pos = 0; pos < cmd.size(); pos++)
    {
        if (cmd[pos] == '%')
        {
            pos++;
            if (pos >= cmd.size())
            {
                continue;
            }
            switch (cmd[pos])
            {
            case 's':
                command += g_decode_filename;
                break;

            case 't':
                command += '\'';
                command += *g_mime.section->m_type_name;
                command += '\'';
                break;

            case '{':
            {
                const std::size_t param_begin = pos + 1;
                const std::size_t param_end = cmd.find('}', param_begin);
                if (param_end == std::string_view::npos)
                {
                    return -1;
                }
                command += '\'';
                command +=
                    mime_find_param(g_mime.section->m_type_params, cmd.substr(param_begin, param_end - param_begin));
                pos = param_end;
                command += '\'';
                break;
            }

            case '%':
                command += '%';
                break;

            case 'n':
            case 'F':
                return -1;
            }
        }
        else
        {
            command += cmd[pos];
        }
    }

    return executor(SH, command);
}
