/* trn/HashTable.h
 */
/* This file is an altered version of a set of hash routines by
** Geoffrey Collyer. See the end of the file for his copyright.
*/
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_HASH_TABLE_H
#define TRN_HASH_TABLE_H

#include <cstddef>
#include <string_view>
#include <vector>

struct HashDatum
{
    char    *dat_ptr;
    unsigned dat_len;
};

struct HashEntry
{
    HashDatum he_data;
    int       he_key_len; // to help verify a match
};

using HashCompareFunc = int(std::string_view key, HashDatum data);

struct HashTable
{
    std::vector<std::vector<HashEntry>> ht_addr;
    char                                ht_magic;
    HashCompareFunc                    *ht_cmp;

    HashTable(unsigned size, HashCompareFunc *cmp_func);
    ~HashTable();

    void store(std::string_view key, HashDatum data);
    void erase(std::string_view key);

    // TODO: private
    std::size_t     bucket_index(std::string_view key);
    std::size_t     find(std::size_t bucket_index, std::string_view key);
    static unsigned hash(std::string_view key);
    static int      default_cmp(std::string_view key, HashDatum data);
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
