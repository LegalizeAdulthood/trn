/* trn/CharsetDecoder.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_CHARSET_DECODER_H
#define TRN_CHARSET_DECODER_H

#include <string>
#include <string_view>

enum CharsetType
{
    CHARSET_ASCII = 0x0000,
    CHARSET_UTF8 = 0x8000,
    CHARSET_ISO8859_1 = 0x4010,
    CHARSET_ISO8859_15 = 0x4011,
    CHARSET_WINDOWS_1252 = 0x4020,
    CHARSET_UNKNOWN = 0x0FFF
};

#define CHARSET_NAME_ASCII "US"
#define CHARSET_NAME_UTF8 "UTF"
#define CHARSET_NAME_ISO8859_1 "Latin1"
#define CHARSET_NAME_ISO8859_15 "Latin9"
#define CHARSET_NAME_WINDOWS_1252 "CP1252"

// Unknown or missing charset names use strict UTF-8. Invalid bytes become U+FFFD.
class CharsetDecoder
{
public:
    explicit CharsetDecoder(std::string_view charset = CHARSET_NAME_UTF8);
    CharsetType charset() const
    {
        return m_charset;
    }
    std::string decode(std::string_view text) const;

private:
    CharsetType m_charset;
};

#endif
