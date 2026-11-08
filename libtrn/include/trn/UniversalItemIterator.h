/* trn/UniversalItemIterator.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_UNIVERSAL_ITEM_ITERATOR_H
#define TRN_UNIVERSAL_ITEM_ITERATOR_H

#include <cstddef>

struct UniversalItem;

class UniversalItemIterator
{
public:
    explicit UniversalItemIterator(UniversalItem *item);
    UniversalItem         &operator*() const;
    UniversalItem         *operator->() const;
    UniversalItemIterator &operator++();
    bool                   operator==(const UniversalItemIterator &other) const;
    bool                   operator!=(const UniversalItemIterator &other) const;

private:
    std::size_t m_index;
};

#endif
