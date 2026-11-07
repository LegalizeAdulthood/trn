/* trn/MimeContext.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_MIME_CONTEXT_H
#define TRN_MIME_CONTEXT_H

#include <trn/MimeSection.h>

#include <string>
#include <string_view>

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

#endif
