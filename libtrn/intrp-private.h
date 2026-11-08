/* intrp-private.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_INTRP_PRIVATE_H
#define TRN_INTRP_PRIVATE_H

#include <string_view>

void skip_interp_cursor(std::string_view &pattern, std::string_view stoppers);

#endif
