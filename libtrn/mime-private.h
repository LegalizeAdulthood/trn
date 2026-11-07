/* mime-private.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_MIME_PRIVATE_H
#define TRN_MIME_PRIVATE_H

#include <config/common.h>
#include <config/string_case_compare.h>

#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>

#define XX 255

extern Uchar s_index_hex[256];

std::size_t mime_skip_whitespace(std::string_view text, std::size_t pos);

template <typename Params>
static std::string mime_find_param(const Params &params, std::string_view param)
{
    for (const typename Params::value_type &raw_param : params)
    {
        const std::string_view text{raw_param};
        std::size_t            pos = mime_skip_whitespace(text, 0);
        const std::size_t      name_begin = pos;
        while (pos < text.size() && text[pos] != ';' && text[pos] != '(' && text[pos] != '=' &&
               !std::isspace(static_cast<unsigned char>(text[pos])))
        {
            pos++;
        }
        const std::string_view name = text.substr(name_begin, pos - name_begin);
        pos = mime_skip_whitespace(text, pos);
        if (name.size() != param.size() || pos == text.size() || text[pos] != '=' || !string_case_equal(name, param))
        {
            continue;
        }

        pos = mime_skip_whitespace(text, pos + 1);
        std::string value;
        if (pos < text.size() && text[pos] == '"')
        {
            pos++;
            value.reserve(text.size() - pos);
            while (pos < text.size() && text[pos] != '"')
            {
                if (text[pos] == '\\' && pos + 1 < text.size() && text[pos + 1] == '"')
                {
                    pos++;
                }
                value.push_back(text[pos++]);
            }
        }
        else
        {
            const std::size_t value_begin = pos;
            while (pos < text.size() && text[pos] != ';' && text[pos] != '(' &&
                   !std::isspace(static_cast<unsigned char>(text[pos])))
            {
                pos++;
            }
            value.assign(text.substr(value_begin, pos - value_begin));
        }
        return value;
    }
    return {};
}

#endif
