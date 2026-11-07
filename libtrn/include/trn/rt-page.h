/* trn/rt-page.h
*/
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_RT_PAGE_H
#define TRN_RT_PAGE_H

#include <trn/opt.h>
#include <trn/rt-select.h>
#include <trn/SelectorPage.h>
#include <trn/univ.h>

#include <cstddef>
#include <string>
#include <string_view>

extern SelectorPage g_sel_page;

extern std::string   g_sel_grp_display_mode;
extern std::string   g_sel_art_display_mode;
extern std::size_t   g_sel_grp_display_mode_index;
extern std::size_t   g_sel_art_display_mode_index;

bool set_sel_mode(char_int ch);
char  current_group_display_mode();
char  current_article_display_mode();
void init_pages(bool fill_last_page);
bool calc_page(Selection u);
void display_page();
void update_page();
void output_sel(int ix, int sel, bool update);
void display_option(int op, int item_index);

#endif
