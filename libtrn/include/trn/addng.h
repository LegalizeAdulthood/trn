/* trn/addng.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#ifndef TRN_ADDNG_H
#define TRN_ADDNG_H

#include <config/typedef.h>
#include <trn/AddGroup.h>
#include <trn/AddGroupTable.h>
#include <trn/enum-flags.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

extern AddGroupTable g_add_groups;
extern bool      g_quick_start;      // -q
extern bool      g_use_add_selector; //

void add_ng_init();
bool find_new_groups();
bool scan_active(bool add_matching);
std::string active_list_pattern();
std::string refine_add_group_list(std::string_view pattern);
void sort_add_groups();

#endif
