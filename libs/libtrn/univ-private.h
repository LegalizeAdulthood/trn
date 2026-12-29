/* univ-private.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_UNIV_PRIVATE_H
#define TRN_UNIV_PRIVATE_H

#include <config/typedef.h>

#include <string_view>

struct UniversalItem;

UniversalItem *univ_add_virt_num(std::string_view desc, std::string_view grp, ArticleNum art);

#endif
