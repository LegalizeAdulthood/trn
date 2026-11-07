/*
 * general-purpose in-core hashing
 */
/* This file is an altered version of a set of hash routines by
 * Geoffrey Collyer.  See hash.c for his copyright.
 */
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_HASH_H
#define TRN_HASH_H

#include <trn/HashTable.h>

#include <cstddef>
#include <functional>
#include <string_view>
#include <vector>

using HashWalkFunc = int(int key_len, HashDatum *data, int extra);
using HashVisitFunc = int(int key_len, HashDatum *data);

struct HashLookupCursor
{
    HashTable  *table{};
    std::size_t bucket{};
    std::size_t index{};
    int         keylen{};

    void store_last(HashDatum data);
    HashDatum fetch(HashTable *tbl, std::string_view key);
    void      walk(HashTable *tbl, HashWalkFunc *node_func, int extra);
    void      walk(HashTable *tbl, const std::function<HashVisitFunc> &node_func);
};

extern HashLookupCursor g_hash_cursor;

#endif
