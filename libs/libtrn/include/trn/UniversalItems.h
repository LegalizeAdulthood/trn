/* trn/UniversalItems.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_UNIVERSAL_ITEMS_H
#define TRN_UNIVERSAL_ITEMS_H

#include <trn/UniversalItemIterator.h>

#include <cstddef>

class UniversalItems
{
public:
    explicit UniversalItems(UniversalItem *first);
    UniversalItemIterator begin() const;
    UniversalItemIterator end() const;

private:
    std::size_t m_first;
};

#endif
