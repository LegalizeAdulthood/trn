/* trn/rt-wumpus.h
*/
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_RT_WUMPUS_H
#define TRN_RT_WUMPUS_H

#include <config/typedef.h>
#include <trn/addng.h>
#include <trn/ThreadTreeView.h>

#include <string>
#include <string_view>
#include <vector>

extern ThreadTreeView g_tree_view;

extern int g_max_tree_lines;

ArticleLine tree_puts(std::string_view orig_line, ArticleLine header_line, int is_subject);
ArticleLine finish_tree(ArticleLine last_line);
void entire_tree(Article *ap);

#endif
