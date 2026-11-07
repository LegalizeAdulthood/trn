/* trn/ArticleInput.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_ARTICLE_INPUT_H
#define TRN_ARTICLE_INPUT_H

#include <config/typedef.h>

#include <cstdio>

struct ArticleInput
{
    ArticlePosition ftell_art();

    ArticlePosition pos{};      // byte position in article file
    ArticleLine     line_num{}; // current line number in article file
    std::FILE      *fp{};       // current article file pointer
    ArticleNum      open_art{}; // the article number we have open
};

#endif
