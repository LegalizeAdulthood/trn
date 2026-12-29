/* trn/NewsgroupOrder.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_NEWSGROUP_ORDER_H
#define TRN_NEWSGROUP_ORDER_H

#include <config/typedef.h>

#include <vector>

struct NewsgroupData;

struct NewsgroupOrder
{
    NewsgroupData *first();
    NewsgroupData *last();
    void           clear();
    void           sync_links();
    void           append(NewsgroupData *np);
    void           pop();
    bool           move(NewsgroupData *np, NewsgroupNum newnum);
    void           sort();

    // TODO: private
    void renumber();

    std::vector<NewsgroupData *> order; // current newsgroup order
    NewsgroupData               *first_newsgroup{};
    NewsgroupData               *last_newsgroup{};
};

#endif
