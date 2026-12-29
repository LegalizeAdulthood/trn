/* trn/MimeSection.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_MIME_SECTION_H
#define TRN_MIME_SECTION_H

#include <trn/CharsetDecoder.h>
#include <trn/decode.h>
#include <trn/enum-flags.h>
#include <trn/HtmlRenderer.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

enum MimeState
{
    NOT_MIME = 0,
    TEXT_MIME,
    ISO_TEXT_MIME,
    MESSAGE_MIME,
    MULTIPART_MIME,
    IMAGE_MIME,
    AUDIO_MIME,
    APP_MIME,
    UNHANDLED_MIME,
    SKIP_MIME,
    DECODE_MIME,
    BETWEEN_MIME,
    END_OF_MIME,
    HTML_TEXT_MIME,
    ALTERNATE_MIME
};

enum MimeSectionFlags : std::uint16_t
{
    MFS_NONE = 0x0000,
    MSF_INLINE = 0x0001,
    MSF_ALTERNATIVE = 0x0002,
    MSF_ALTERNADONE = 0x0004
};
DECLARE_FLAGS_ENUM(MimeSectionFlags, std::uint16_t);

struct MimeSection
{
    void        mime_clear_struct();
    void        set_attachment(MimeState type, std::string_view filename, MimeEncoding encoding, int part, int total);
    void        mime_parse_type(std::string_view text);
    void        mime_parse_disposition(std::string_view text);
    void        mime_parse_encoding(std::string_view text);
    std::string decode_text_chunk(std::string_view bytes, bool final = false);
    std::string mime_description() const;
    int         end_of_section(std::string_view bp, MimeSection **boundary_section = nullptr);

    MimeSection               *m_prev;
    std::optional<std::string> m_filename;
    std::optional<std::string> m_type_name;
    std::vector<std::string>   m_type_params;
    CharsetDecoder             m_decoder{};
    std::string                m_decoder_pending;
    std::optional<std::string> m_boundary;
    HtmlRenderer               html;
    MimeState                  m_type;
    MimeEncoding               m_encoding;
    short                      m_part;
    short                      m_total;
    short                      m_boundary_len;
    MimeSectionFlags           m_flags;
};

#endif
