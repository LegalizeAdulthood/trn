/* UniversalItemIterator.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/UniversalItemIterator.h>

#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/univ.h>

#include <cassert>
#include <cctype>
#include <cstdio>

UniversalItemIterator::UniversalItemIterator(UniversalItem *item) :
    m_index{g_univ.position(item)}
{
}

UniversalItem &UniversalItemIterator::operator*() const
{
    assert(m_index < g_univ.items.size());
    return g_univ.items[m_index];
}

UniversalItem *UniversalItemIterator::operator->() const
{
    assert(m_index < g_univ.items.size());
    return &g_univ.items[m_index];
}

UniversalItemIterator &UniversalItemIterator::operator++()
{
    assert(m_index < g_univ.items.size());
    ++m_index;
    return *this;
}

bool UniversalItemIterator::operator==(const UniversalItemIterator &other) const
{
    const bool at_end = m_index >= g_univ.items.size();
    const bool other_at_end = other.m_index >= g_univ.items.size();
    if (at_end || other_at_end)
    {
        return at_end == other_at_end;
    }
    return m_index == other.m_index;
}

bool UniversalItemIterator::operator!=(const UniversalItemIterator &other) const
{
    return !(*this == other);
}
