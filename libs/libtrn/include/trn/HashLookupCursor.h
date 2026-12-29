/* trn/HashLookupCursor.h
 */
/* This file is an altered version of a set of hash routines by
** Geoffrey Collyer. See the end of the file for his copyright.
*/
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_HASH_LOOKUP_CURSOR_H
#define TRN_HASH_LOOKUP_CURSOR_H

#include <trn/HashTable.h>

#include <cstddef>
#include <functional>
#include <string_view>

using HashWalkFunc = int(int key_len, HashDatum *data, int extra);
using HashVisitFunc = int(int key_len, HashDatum *data);

struct HashLookupCursor
{
    HashTable  *table{};
    std::size_t bucket{};
    std::size_t index{};
    int         keylen{};

    void      store_last(HashDatum data);
    HashDatum fetch(HashTable *tbl, std::string_view key);
    void      walk(HashTable *tbl, HashWalkFunc *node_func, int extra);
    void      walk(HashTable *tbl, const std::function<HashVisitFunc> &node_func);
};

#endif

/*
 * Copyright (c) 1992 Geoffrey Collyer
 * All rights reserved.
 * Written by Geoffrey Collyer.
 *
 * This software is not subject to any license of the American Telephone
 * and Telegraph Company, the Regents of the University of California, or
 * the Free Software Foundation.
 *
 * Permission is granted to anyone to use this software for any purpose on
 * any computer system, and to alter it and redistribute it freely, subject
 * to the following restrictions:
 *
 * 1. The author is not responsible for the consequences of use of this
 *    software, no matter how awful, even if they arise from flaws in it.
 *
 * 2. The origin of this software must not be misrepresented, either by
 *    explicit claim or by omission.  Since few users ever read sources,
 *    credits must appear in the documentation.
 *
 * 3. Altered versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.  Since few users
 *    ever read sources, credits must appear in the documentation.
 *
 * 4. This notice may not be removed or altered.
 */
