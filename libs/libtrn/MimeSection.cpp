/* MimeSection.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/MimeSection.h>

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

// Free up this mime structure's resources
void MimeSection::mime_clear_struct()
{
    m_filename.reset();
    m_type_name.reset();
    m_type_params.clear();
    m_boundary.reset();
    m_decoder = CharsetDecoder{};
    m_decoder_pending.clear();
    html.blocks.clear();
    html.tag_word.clear();
    m_type = NOT_MIME;
    m_encoding = MENCODE_NONE;
    m_total = 0;
    m_part = 0;
    m_boundary_len = 0;
    m_flags = MFS_NONE;
    html.flags = HF_NONE;
    html.line_start = 0;
}

void MimeSection::set_attachment(MimeState type, std::string_view filename, MimeEncoding encoding, int part, int total)
{
    m_type = type;
    if (!filename.empty())
    {
        m_filename = filename;
    }
    else
    {
        m_filename.reset();
    }
    m_encoding = encoding;
    m_part = part;
    m_total = total;
}

// Use the Content-Type to set values in the mime structure
void MimeSection::mime_parse_type(std::string_view text)
{
    m_type_name.reset();
    m_type_params.clear();
    m_decoder = CharsetDecoder{};
    m_decoder_pending.clear();

    const MimeParamViews parsed = mime_parse_params(text);
    m_type_params.reserve(parsed.params.size());
    for (const std::string_view param : parsed.params)
    {
        m_type_params.emplace_back(param);
    }
    if (parsed.value.empty())
    {
        m_type = NOT_MIME;
        return;
    }
    m_type_name = parsed.value;
    const std::string_view type_name{*m_type_name};
    std::string            t = mime_find_param(m_type_params, "name");
    if (!t.empty())
    {
        m_filename = t;
    }

    if (string_case_equal(type_name.substr(0, 4), "text"))
    {
        m_type = TEXT_MIME;
        std::string_view sub_type = type_name.substr(4);
        if (sub_type.empty() || sub_type.front() != '/')
        {
            return;
        }
        sub_type.remove_prefix(1);
        t = mime_find_param(m_type_params, "charset");
        m_decoder = CharsetDecoder{t.empty() ? CHARSET_NAME_UTF8 : std::string_view{t}};
        if (string_case_equal(sub_type.substr(0, 4), "html"))
        {
            m_type = HTML_TEXT_MIME;
        }
        else if (string_case_equal(sub_type.substr(0, 7), "x-vcard"))
        {
            m_type = UNHANDLED_MIME;
        }
        return;
    }

    if (string_case_equal(type_name.substr(0, 8), "message/"))
    {
        const std::string_view sub_type = type_name.substr(8);
        m_type = MESSAGE_MIME;
        if (string_case_equal(sub_type, "partial"))
        {
            const auto parse_part_number = [](std::string_view value)
            {
                int                          number{};
                const std::from_chars_result result =
                    std::from_chars(value.data(), value.data() + value.size(), number);
                if (result.ec != std::errc{})
                {
                    return short{};
                }
                return static_cast<short>(number);
            };
            t = mime_find_param(m_type_params, "id");
            if (t.empty())
            {
                return;
            }
            m_filename = t;
            t = mime_find_param(m_type_params, "number");
            if (!t.empty())
            {
                m_part = parse_part_number(t);
            }
            t = mime_find_param(m_type_params, "total");
            if (!t.empty())
            {
                m_total = parse_part_number(t);
            }
            if (!m_total)
            {
                m_part = 0;
                return;
            }
            return;
        }
        return;
    }

    if (string_case_equal(type_name.substr(0, 10), "multipart/"))
    {
        const std::string_view sub_type = type_name.substr(10);
        t = mime_find_param(m_type_params, "boundary");
        if (t.empty())
        {
            m_type = UNHANDLED_MIME;
            return;
        }
        if (string_case_equal(sub_type.substr(0, 11), "alternative"))
        {
            m_flags |= MSF_ALTERNATIVE;
        }
        m_boundary = t;
        m_boundary_len = static_cast<short>(t.size());
        m_type = MULTIPART_MIME;
        return;
    }

    if (string_case_equal(type_name.substr(0, 6), "image/"))
    {
        m_type = IMAGE_MIME;
        return;
    }

    if (string_case_equal(type_name.substr(0, 6), "audio/"))
    {
        m_type = AUDIO_MIME;
        return;
    }

    m_type = UNHANDLED_MIME;
}

std::string MimeSection::decode_text_chunk(std::string_view bytes, bool final)
{
    std::string text = std::move(m_decoder_pending);
    m_decoder_pending.clear();
    text += bytes;
    if (!final && (m_decoder.charset() == CHARSET_UTF8 || m_decoder.charset() == CHARSET_UNKNOWN))
    {
        for (std::size_t pos = 0; pos < text.size();)
        {
            const std::string_view remaining{std::string_view{text}.substr(pos)};
            const Utf8Scalar       scalar = decode_utf8_scalar(remaining);
            if (scalar.code_point == INVALID_CODE_POINT)
            {
                const unsigned char lead = static_cast<unsigned char>(remaining.front());
                const std::size_t   width = lead >= 0xC2 && lead <= 0xDF   ? 2
                                            : lead >= 0xE0 && lead <= 0xEF ? 3
                                            : lead >= 0xF0 && lead <= 0xF4 ? 4
                                                                           : 1;
                if (remaining.size() < width && std::all_of(remaining.begin() + 1, remaining.end(),
                                                            [](unsigned char c) { return (c & 0xC0) == 0x80; }))
                {
                    m_decoder_pending = remaining;
                    text.resize(pos);
                    break;
                }
            }
            pos += scalar.byte_count;
        }
    }
    return m_decoder.decode(text);
}

// Use the Content-Disposition to set values in the mime structure
void MimeSection::mime_parse_disposition(std::string_view text)
{
    const MimeParamViews parsed = mime_parse_params(text);
    if (string_case_equal(parsed.value, "inline"))
    {
        m_flags |= MSF_INLINE;
    }

    const std::string filename = mime_find_param(parsed.params, "filename");
    if (!filename.empty())
    {
        m_filename = filename;
    }
}

// Use the Content-Transfer-Encoding to set values in the mime structure
void MimeSection::mime_parse_encoding(std::string_view text)
{
    const std::size_t token_begin = mime_skip_whitespace(text, 0);
    std::string_view  token = text.substr(token_begin);
    const auto        consume_token = [&token](std::string_view prefix)
    {
        if (token.size() < prefix.size() || !string_case_equal(token.substr(0, prefix.size()), prefix))
        {
            return false;
        }
        token.remove_prefix(prefix.size());
        return true;
    };
    if (token.empty())
    {
        m_encoding = MENCODE_NONE;
        return;
    }
    if (token.front() == '7' || token.front() == '8')
    {
        if (token.size() >= 4 && string_case_equal(token.substr(1, 3), "bit"))
        {
            token.remove_prefix(4);
            m_encoding = MENCODE_NONE;
        }
    }
    else if (consume_token("quoted-printable"))
    {
        m_encoding = MENCODE_QPRINT;
    }
    else if (consume_token("binary"))
    {
        m_encoding = MENCODE_NONE;
    }
    else if (consume_token("base64"))
    {
        m_encoding = MENCODE_BASE64;
    }
    else if (consume_token("x-uue"))
    {
        m_encoding = MENCODE_UUE;
        consume_token("ncode");
    }
    else
    {
        m_encoding = MENCODE_UNHANDLED;
        return;
    }
    if (!token.empty() && !std::isspace(static_cast<unsigned char>(token.front())) && token.front() != ';' &&
        token.front() != '(')
    {
        m_encoding = MENCODE_UNHANDLED;
    }
}

int MimeSection::end_of_section(std::string_view bp, MimeSection **boundary_section)
{
    if (boundary_section)
    {
        *boundary_section = nullptr;
    }
    if (bp.size() >= 2 && bp.substr(bp.size() - 2) == "\r\n")
    {
        bp.remove_suffix(2);
    }
    for (MimeSection *mp = m_prev; mp; mp = mp->m_prev)
    {
        if (!mp->m_boundary_len)
        {
            continue;
        }
        // have we read all the data in this part?
        const std::string_view boundary{*mp->m_boundary};
        const std::size_t      marker_len = 2 + boundary.size();
        if (bp.size() >= marker_len && bp[0] == '-' && bp[1] == '-' && bp.substr(2, boundary.size()) == boundary)
        {
            const std::string_view rest = bp.substr(marker_len);
            int                    result = 0;
            if (rest.size() >= 2 && rest[0] == '-' && rest[1] == '-' && (rest.size() == 2 || rest[2] == '\n'))
            {
                result = 2;
            }
            else if (rest.empty() || rest[0] == '\n')
            {
                result = 1;
            }
            if (result)
            {
                if (boundary_section)
                {
                    *boundary_section = mp;
                }
                return result;
            }
        }
    }
    return 0;
}

std::string MimeSection::mime_description() const
{
    return fmt::format("[Attachment type={}, name={}]\n", *m_type_name,
                       decode_fix_filename(m_filename ? *m_filename : "unknown"));
}
