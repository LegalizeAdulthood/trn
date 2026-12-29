// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_TESTS_SUPPORT_HASH_TABLE_OWNER_H
#define TRN_TESTS_SUPPORT_HASH_TABLE_OWNER_H

#include <trn/HashTable.h>

#include <string>

namespace test_support
{

class HashTableOwner
{
public:
    explicit HashTableOwner(unsigned size = 17, HashCompareFunc cmp_func = nullptr);
    HashTableOwner(const HashTableOwner &) = delete;
    HashTableOwner &operator=(const HashTableOwner &) = delete;
    ~HashTableOwner();

    HashTable *get() const
    {
        return m_table;
    }

private:
    HashTable *m_table{};
};

HashDatum make_datum(std::string &text, unsigned length);

} // namespace test_support

#endif
