/* head-internal.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_HEAD_INTERNAL_H
#define TRN_HEAD_INTERNAL_H

#include <config/common.h>

#include <string>
#include <string_view>

#ifdef DEBUG
void dump_header(const char *where);
#endif
std::string header_line_text(std::string_view line);

#endif
