/* CharsetDecoder.cpp - Functions for handling Unicode sort of properly
 *
 * vi: set sw=4 ts=8 ai sm noet :
 */
// This file written 2020 by Ambrose Li
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/CharsetDecoder.h>

#include <internal/utf-internal.h>

#include <config/string_case_compare.h>

#define XXXXXX INVALID_CODE_POINT

const CodePoint s_cp1252_himap[128] = {
    // clang-format off
    0x20ac, XXXXXX, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021,     0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, XXXXXX, 0x017d, XXXXXX,
    XXXXXX, 0x2018, 0x2019, 0x201c, 0x201d, 0x00b7, 0x2013, 0x2014,     0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, XXXXXX, 0x017e, 0x0178,
    0x00a0, 0x00a1, 0x00a2, 0x00a3, 0x00a4, 0x00a5, 0x00a6, 0x00a7,     0x00a8, 0x00a9, 0x00aa, 0x00ab, 0x00ac, XXXXXX, 0x00ae, 0x00af,
    0x00b0, 0x00b1, 0x00b2, 0x00b3, 0x00b4, 0x00b5, 0x00b6, 0x00b7,     0x00b8, 0x00b9, 0x00ba, 0x00bb, 0x00bc, 0x00bd, 0x00be, 0x00bf,
    0x00c0, 0x00c1, 0x00c2, 0x00c3, 0x00c4, 0x00c5, 0x00c6, 0x00c7,     0x00c8, 0x00c9, 0x00ca, 0x00cb, 0x00cc, 0x00cd, 0x00ce, 0x00cf,
    0x00d0, 0x00d1, 0x00d2, 0x00d3, 0x00d4, 0x00d5, 0x00d6, 0x00d7,     0x00d8, 0x00d9, 0x00da, 0x00db, 0x00dc, 0x00dd, 0x00de, 0x00df,
    0x00e0, 0x00e1, 0x00e2, 0x00e3, 0x00e4, 0x00e5, 0x00e6, 0x00e7,     0x00e8, 0x00e9, 0x00ea, 0x00eb, 0x00ec, 0x00ed, 0x00ee, 0x00ef,
    0x00f0, 0x00f1, 0x00f2, 0x00f3, 0x00f4, 0x00f5, 0x00f6, 0x00f7,     0x00f8, 0x00f9, 0x00fa, 0x00fb, 0x00fc, 0x00fd, 0x00fe, 0x00ff,
    // clang-format on
};

const CodePoint s_iso8859_1_himap[128] = {
    // clang-format off
    XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX,     XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX,
    XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX,     XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX,
    0x00a0, 0x00a1, 0x00a2, 0x00a3, 0x00a4, 0x00a5, 0x00a6, 0x00a7,     0x00a8, 0x00a9, 0x00aa, 0x00ab, 0x00ac, XXXXXX, 0x00ae, 0x00af,
    0x00b0, 0x00b1, 0x00b2, 0x00b3, 0x00b4, 0x00b5, 0x00b6, 0x00b7,     0x00b8, 0x00b9, 0x00ba, 0x00bb, 0x00bc, 0x00bd, 0x00be, 0x00bf,
    0x00c0, 0x00c1, 0x00c2, 0x00c3, 0x00c4, 0x00c5, 0x00c6, 0x00c7,     0x00c8, 0x00c9, 0x00ca, 0x00cb, 0x00cc, 0x00cd, 0x00ce, 0x00cf,
    0x00d0, 0x00d1, 0x00d2, 0x00d3, 0x00d4, 0x00d5, 0x00d6, 0x00d7,     0x00d8, 0x00d9, 0x00da, 0x00db, 0x00dc, 0x00dd, 0x00de, 0x00df,
    0x00e0, 0x00e1, 0x00e2, 0x00e3, 0x00e4, 0x00e5, 0x00e6, 0x00e7,     0x00e8, 0x00e9, 0x00ea, 0x00eb, 0x00ec, 0x00ed, 0x00ee, 0x00ef,
    0x00f0, 0x00f1, 0x00f2, 0x00f3, 0x00f4, 0x00f5, 0x00f6, 0x00f7,     0x00f8, 0x00f9, 0x00fa, 0x00fb, 0x00fc, 0x00fd, 0x00fe, 0x00ff,
    // clang-format on
};

const CodePoint s_iso8859_15_himap[128] = {
    // clang-format off
    XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX,     XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX,
    XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX,     XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX, XXXXXX,
    0x00a0, 0x00a1, 0x00a2, 0x00a3, 0x20ac, 0x00a5, 0x0160, 0x00a7,     0x0161, 0x00a9, 0x00aa, 0x00ab, 0x00ac, XXXXXX, 0x00ae, 0x00af,
    0x00b0, 0x00b1, 0x00b2, 0x00b3, 0x017d, 0x00b5, 0x00b6, 0x00b7,     0x017e, 0x00b9, 0x00ba, 0x00bb, 0x0152, 0x0153, 0x0178, 0x00bf,
    0x00c0, 0x00c1, 0x00c2, 0x00c3, 0x00c4, 0x00c5, 0x00c6, 0x00c7,     0x00c8, 0x00c9, 0x00ca, 0x00cb, 0x00cc, 0x00cd, 0x00ce, 0x00cf,
    0x00d0, 0x00d1, 0x00d2, 0x00d3, 0x00d4, 0x00d5, 0x00d6, 0x00d7,     0x00d8, 0x00d9, 0x00da, 0x00db, 0x00dc, 0x00dd, 0x00de, 0x00df,
    0x00e0, 0x00e1, 0x00e2, 0x00e3, 0x00e4, 0x00e5, 0x00e6, 0x00e7,     0x00e8, 0x00e9, 0x00ea, 0x00eb, 0x00ec, 0x00ed, 0x00ee, 0x00ef,
    0x00f0, 0x00f1, 0x00f2, 0x00f3, 0x00f4, 0x00f5, 0x00f6, 0x00f7,     0x00f8, 0x00f9, 0x00fa, 0x00fb, 0x00fc, 0x00fd, 0x00fe, 0x00ff,
    // clang-format on
};

static const CharsetDesc s_charset_descs[] = {
    // Tags defined in trn/utf.h go first; these are short labels for charsubst.cpp
    // clang-format off
    { CHARSET_NAME_ASCII, CHARSET_ASCII, nullptr },
    { "us-ascii", CHARSET_ASCII, nullptr },
    { "ascii", CHARSET_ASCII, nullptr },

    { CHARSET_NAME_UTF8, CHARSET_UTF8, nullptr },
    { "utf-8", CHARSET_UTF8, nullptr },
    { "utf8", CHARSET_UTF8, nullptr },

    { CHARSET_NAME_ISO8859_1, CHARSET_ISO8859_1, s_iso8859_1_himap },
    { "iso8859-1", CHARSET_ISO8859_1, s_iso8859_1_himap },
    { "iso-8859-1", CHARSET_ISO8859_1, s_iso8859_1_himap },

    { CHARSET_NAME_ISO8859_15, CHARSET_ISO8859_15, s_iso8859_15_himap },
    { "iso8859-15", CHARSET_ISO8859_15, s_iso8859_15_himap },
    { "iso-8859-15", CHARSET_ISO8859_15, s_iso8859_15_himap },

    { CHARSET_NAME_WINDOWS_1252, CHARSET_WINDOWS_1252, s_cp1252_himap },
    { "cp1252", CHARSET_WINDOWS_1252, s_cp1252_himap },
    { "windows-1252", CHARSET_WINDOWS_1252, s_cp1252_himap },

    { nullptr, CHARSET_UNKNOWN, nullptr }
    // clang-format on
};

CharsetType find_charset(std::string_view s)
{
    if (s.empty())
    {
        return CHARSET_UNKNOWN;
    }

    for (int i = 0;; ++i)
    {
        const char *name = s_charset_descs[i].name;
        if (name == nullptr)
        {
            break;
        }
        if (string_case_equal(s, name))
        {
            return s_charset_descs[i].id;
        }
    }
    return CHARSET_UNKNOWN;
}

const CharsetDesc *find_charset_desc(int id)
{
    const CharsetDesc *it = nullptr;
    for (int i = 0;; i += 1)
    {
        const CharsetDesc *node = &s_charset_descs[i];
        if (node->name == nullptr)
        {
            break;
        }
        if (id == node->id)
        {
            it = node;
        }
        if (it != nullptr)
        {
            break;
        }
    }
    return it;
}

CharsetDecoder::CharsetDecoder(std::string_view charset) :
    m_charset{find_charset(charset)}
{
}

std::string CharsetDecoder::decode(std::string_view text) const
{
    std::string result;
    result.reserve(text.size());
    while (!text.empty())
    {
        CodePoint   scalar = static_cast<unsigned char>(text.front());
        std::size_t count = 1;
        if (m_charset == CHARSET_UTF8 || m_charset == CHARSET_UNKNOWN)
        {
            const Utf8Scalar decoded = decode_utf8_scalar(text);
            scalar = decoded.code_point;
            count = decoded.byte_count;
        }
        else if (m_charset == CHARSET_ASCII && scalar >= 0x80)
        {
            scalar = INVALID_CODE_POINT;
        }
        else if (m_charset == CHARSET_ISO8859_15 && scalar >= 0xA0 && scalar != 0xAD)
        {
            scalar = s_iso8859_15_himap[scalar - 0x80];
        }
        else if (m_charset == CHARSET_WINDOWS_1252 && scalar >= 0x80)
        {
            scalar = s_cp1252_himap[scalar - 0x80];
        }
        result += encode_utf8_scalar(scalar == INVALID_CODE_POINT ? 0xFFFD : scalar);
        text.remove_prefix(count);
    }
    return result;
}
