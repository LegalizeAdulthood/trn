/* trn/HtmlRenderer.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_HTML_RENDERER_H
#define TRN_HTML_RENDERER_H

#include <trn/enum-flags.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

struct HtmlBlock
{
    int tag_num;
    int count;
    int indent;
};

// Only used with HTMLTEXT_MIME
enum HtmlFlags : std::uint16_t
{
    HF_NONE = 0x0000,
    HF_IN_TAG = 0x0001,
    HF_IN_COMMENT = 0x0002,
    HF_IN_HIDING = 0x0004,
    HF_IN_PRE = 0x0008,
    HF_IN_DQUOTE = 0x0010,
    HF_IN_SQUOTE = 0x0020,
    HF_QUEUED_P = 0x0040,
    HF_P_OK = 0x0080,
    HF_QUEUED_NL = 0x0100,
    HF_NL_OK = 0x0200,
    HF_NEED_INDENT = 0x0400,
    HF_SPACE_OK = 0x0800,
    HF_COMPACT = 0x1000
};
DECLARE_FLAGS_ENUM(HtmlFlags, std::uint16_t);

struct HtmlRenderer
{
    std::string filter(std::string_view f, std::string_view prefix = {}, int base_offset = 0);

    // TODO: private
    int  append_indent(std::string &output);
    void do_newline(std::string &output, HtmlFlags flag);
    void output_prep(std::string &output);
    void wrap_output(std::string &output);
    void tag_action(std::string &output, std::string_view word, bool opening_tag);
    void filter_into(std::string &output, std::string_view input);

    HtmlFlags              flags;
    int                    line_start;
    std::vector<HtmlBlock> blocks;
    std::string            tag_word;
    int                    word_wrap_in_pre{};
    int                    normal_word_wrap{};
    int                    word_wrap{};
};

#endif
