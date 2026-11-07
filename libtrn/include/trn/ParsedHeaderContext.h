/* trn/ParsedHeaderContext.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_PARSED_HEADER_CONTEXT_H
#define TRN_PARSED_HEADER_CONTEXT_H

#include <trn/HeaderTypes.h>

#include <array>
#include <string>
#include <string_view>

struct Article;

struct ParsedHeaderContext
{
    ArticleNum                            parsed_art{}; // the article number we've parsed
    HeaderLineType                        in_header{};  // are we decoding the header?
    std::string                           head_buf;
    Article                              *parsed_artp{}; // the article ptr we've parsed
    bool                                  first_one{};   // is this the 1st occurrence of this header line?
    bool                                  reading_nntp_header{};
    std::array<HeaderPosition, HEAD_LAST> positions{};

    void start_header(ArticleNum artnum);
    // Restart a parsed header's presentation without discarding its offsets.
    void restart_header(ArticleNum artnum);
    bool parse_line(std::string_view art_buf, int new_hide, int old_hide);
    void locate_custom();

    // TODO: private
    void        end_line();
    bool        line_span(HeaderLineType which_line, char *&line, int &size);
    std::string current_line_text(HeaderLineType which_line);
};

#endif
