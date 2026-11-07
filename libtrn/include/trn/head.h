/* trn/head.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_HEAD_H
#define TRN_HEAD_H

#include <config/typedef.h>
#include <trn/HeaderRules.h>
#include <trn/ParsedHeaderContext.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

struct Article;

extern ParsedHeaderContext g_parsed_header;

extern HeaderRules g_header_rules;

enum
{
    PREFETCH_SIZE = 5
};

void head_init();
void head_final();

HeaderLineType get_header_num(std::string_view header_name);
void           end_header();
bool           parse_header(ArticleNum art_num);
std::string    fetch_lines(ArticleNum art_num, HeaderLineType which_line);
void           prefetch_lines(ArticleNum art_num, HeaderLineType which_line);
std::string    prefetch_lines_copy(ArticleNum art_num, HeaderLineType which_line);
inline void    prefetch_subj(ArticleNum art_num)
{
    prefetch_lines(art_num, SUBJ_LINE);
}
inline std::string fetch_subj_copy(ArticleNum art_num)
{
    return prefetch_lines_copy(art_num, SUBJ_LINE);
}
inline void prefetch_xref(ArticleNum art_num)
{
    prefetch_lines(art_num, XREF_LINE);
}

#endif
