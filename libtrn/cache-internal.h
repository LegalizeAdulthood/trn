/* cache-internal.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_CACHE_INTERNAL_H
#define TRN_CACHE_INTERNAL_H

#include <trn/HashTable.h>

#include <string_view>

int subject_cmp(std::string_view key, HashDatum data);

#endif
