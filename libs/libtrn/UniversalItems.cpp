/* UniversalItems.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/UniversalItems.h>

#include <trn/rcstuff.h>
#include <trn/univ.h>

UniversalItems::UniversalItems(UniversalItem *first) :
    m_first{g_univ.position(first)}
{
}

UniversalItemIterator UniversalItems::begin() const
{
    return UniversalItemIterator{m_first < g_univ.items.size() ? &g_univ.items[m_first] : nullptr};
}

UniversalItemIterator UniversalItems::end() const
{
    return UniversalItemIterator{nullptr};
}
