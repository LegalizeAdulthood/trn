/* trn/art.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_ART_H
#define TRN_ART_H

#include <config/common.h>
#include <config/typedef.h>
#include <trn/ArticlePager.h>

#include <string>
#include <string_view>

extern ArticlePager g_pager;

extern ArticleLine     g_first_view;        //
extern ArticlePosition g_raw_art_size;      // size in bytes of raw article
extern ArticlePosition g_art_size;          // size in bytes of article
extern std::string     g_art_line;          // place for article lines

extern bool g_dont_filter_control; // -j

void pager_mouse(int btn, int x, int y, int btn_clk, int x_clk, int y_clk);

#endif
