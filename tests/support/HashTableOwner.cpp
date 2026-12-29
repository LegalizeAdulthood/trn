// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <support/HashTableOwner.h>

namespace test_support
{

HashTableOwner::HashTableOwner(unsigned size, HashCompareFunc cmp_func) :
    m_table{new HashTable(size, cmp_func)}
{
}

HashTableOwner::~HashTableOwner()
{
    delete m_table;
}

HashDatum make_datum(std::string &text, unsigned length)
{
    return {text.data(), length};
}

} // namespace test_support
