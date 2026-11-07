/* trn/mime.h
 */
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_MIME_H
#define TRN_MIME_H

#include <trn/decode.h>
#include <trn/enum-flags.h>
#include <trn/HtmlRenderer.h>
#include <trn/MimeCapRegistry.h>
#include <trn/MimeContext.h>
#include <trn/MimeSection.h>
#include <trn/utf.h>

#include <cstdint>
#include <cstdio>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct MimeParamViews
{
    std::string_view              value;
    std::vector<std::string_view> params;
};

extern MimeContext  g_mime;
extern std::string  g_multipart_separator;
extern bool         g_auto_view_inline;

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
