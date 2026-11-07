/* trn/mime.h
 */
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_MIME_H
#define TRN_MIME_H

#include <trn/decode.h>
#include <trn/enum-flags.h>
#include <trn/HtmlRenderer.h>
#include <trn/utf.h>

#include <cstdint>
#include <cstdio>
#include <functional>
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

struct MimeParamViews
{
    std::string_view              value;
    std::vector<std::string_view> params;
};

struct MimeSection
{
    void mime_clear_struct();
    void        set_attachment(MimeState type, std::string_view filename, MimeEncoding encoding, int part, int total);
    void mime_parse_type(std::string_view text);
    void mime_parse_disposition(std::string_view text);
    void mime_parse_encoding(std::string_view text);
    std::string decode_text_chunk(std::string_view bytes, bool final = false);
    std::string mime_description() const;
    int         end_of_section(std::string_view bp, MimeSection **boundary_section = nullptr);

    MimeSection     *m_prev;
    std::optional<std::string> m_filename;
    std::optional<std::string> m_type_name;
    std::vector<std::string>   m_type_params;
    CharsetDecoder             m_decoder{};
    std::string                m_decoder_pending;
    std::optional<std::string> m_boundary;
    HtmlRenderer               html;
    MimeState                  m_type;
    MimeEncoding     m_encoding;
    short            m_part;
    short            m_total;
    short            m_boundary_len;
    MimeSectionFlags m_flags;
};

struct MimeContext
{
    void push_section();
    void unwind_sections(const MimeSection *boundary, const MimeSection *other_boundary);
    int  end_of_section(std::string_view bp, MimeSection **boundary_section = nullptr)
    {
        return section->end_of_section(bp, boundary_section);
    }
    std::string filter(std::string_view f, std::string_view prefix = {}, int base_offset = 0)
    {
        return section->html.filter(f, prefix, base_offset);
    }
    std::string decode_text_chunk(std::string_view bytes, bool final = false)
    {
        return section->decode_text_chunk(bytes, final);
    }
    bool has_pending_text() const
    {
        return !section->m_decoder_pending.empty();
    }
    bool at_top_level() const
    {
        return section->m_prev == nullptr;
    }
    std::string description() const
    {
        return section->mime_description();
    }
    void set_attachment(MimeState type, std::string_view filename, MimeEncoding encoding, int part, int total)
    {
        section->set_attachment(type, filename, encoding, part, total);
    }

    // TODO: private
    bool pop_section();
    void init_sections();

    MimeSection      article{};
    MimeSection     *section{&article};
    MimeState        state{};
    std::string_view getc_line;
    bool             is_mime{};         // process mime in an article?
    bool             multimedia_mime{}; // images/audio to see/hear?
};

extern MimeContext  g_mime;
extern std::string  g_multipart_separator;
extern bool         g_auto_view_inline;

enum MimeCapFlags : std::uint8_t
{
    MCF_NONE = 0x00,
    MCF_NEEDS_TERMINAL = 0x01,
    MCF_COPIOUS_OUTPUT = 0x02
};
DECLARE_FLAGS_ENUM(MimeCapFlags, std::uint8_t);

struct MimeCapEntry
{
    std::string  content_type;
    std::string  command;
    std::string  test_command;
    std::string  description;
    MimeCapFlags flags{};
};

using MimeExecutor = std::function<int(std::string_view shell, std::string_view cmd)>;

struct MimeCapRegistry
{
    void          set_executor(MimeExecutor executor);
    void          read_mimecap(std::string_view mcname);
    int           exec(std::string_view cmd);
    MimeCapEntry *find(std::string_view contenttype, MimeCapFlags skip_flags);
    void          init();
    void          final();

    std::vector<MimeCapEntry> entries;
    MimeExecutor              executor;
};

extern MimeCapRegistry g_mimecap;

bool          mime_types_match(std::string_view ct, std::string_view pat);
void          mime_set_article();
void           mime_parse_sub_header(std::FILE *ifp, std::string_view first_line);
bool           mime_set_state(std::string_view bp);
MimeParamViews mime_parse_params(std::string_view text);
void          mime_decode_article(bool view);
std::string    qp_decode_string(std::string_view f, bool in_header);
DecodeState   qp_decode(std::FILE *ifp, DecodeState state);
std::string    b64_decode_string(std::string_view f);
DecodeState   b64_decode(std::FILE *ifp, DecodeState state);
DecodeState   cat_decode(std::FILE *ifp, DecodeState state);

#endif
