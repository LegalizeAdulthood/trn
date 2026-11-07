/* NewsgroupOrder.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/NewsgroupOrder.h>

#include <algorithm>
#include <charconv>
#include <config/common.h>
#include <config/env.h>
#include <config/fdio.h>
#include <config/string_case_compare.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fmt/format.h>
#include <string>
#include <string_view>
#include <system_error>
#include <trn/bits.h>
#include <trn/cache.h>
#include <trn/change_dir.h>
#include <trn/datasrc.h>
#include <trn/final.h>
#include <trn/head.h>
#include <trn/kfile.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/nntp.h>
#include <trn/rcln.h>
#include <trn/rcstuff.h>
#include <trn/rt-select.h>
#include <trn/rthread.h>
#include <trn/scanart.h>
#include <trn/score.h>
#include <trn/size_cast.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>
#include <utility>
#include <vector>

static int newsgroup_order_number(const NewsgroupData *np1, const NewsgroupData *np2)
{
    return (int) (np1->m_num.value_of() - np2->m_num.value_of()) * g_sel.direction;
}

static int newsgroup_order_group_name(const NewsgroupData *np1, const NewsgroupData *np2)
{
    return string_case_compare(np1->m_rc_line, np2->m_rc_line) * g_sel.direction;
}

static int newsgroup_order_count(const NewsgroupData *np1, const NewsgroupData *np2)
{
    int eq = (int) (np1->m_to_read - np2->m_to_read);
    if (eq != 0)
    {
        return eq * g_sel.direction;
    }
    return (int) (np1->m_num.value_of() - np2->m_num.value_of());
}

NewsgroupData *NewsgroupOrder::first()
{
    return order.empty() ? nullptr : order.front();
}

NewsgroupData *NewsgroupOrder::last()
{
    return order.empty() ? nullptr : order.back();
}

void NewsgroupOrder::clear()
{
    order.clear();
    first_newsgroup = nullptr;
    last_newsgroup = nullptr;
}

void NewsgroupOrder::append(NewsgroupData *np)
{
    np->m_prev = last_newsgroup;
    np->m_next = nullptr;
    np->m_num = NewsgroupNum{size_cast<long>(order)};
    if (last_newsgroup)
    {
        last_newsgroup->m_next = np;
    }
    else
    {
        first_newsgroup = np;
    }
    order.push_back(np);
    last_newsgroup = np;
}

void NewsgroupOrder::pop()
{
    if (order.empty())
    {
        return;
    }
    NewsgroupData *np = order.back();
    order.pop_back();
    np->m_prev = nullptr;
    np->m_next = nullptr;
    sync_links();
}

bool NewsgroupOrder::move(NewsgroupData *np, NewsgroupNum newnum)
{
    auto it = std::find(order.begin(), order.end(), np);
    if (it == order.end())
    {
        return false;
    }
    order.erase(it);

    long target = newnum.value_of();
    if (target < 0)
    {
        target = 0;
    }
    const auto        target_pos = static_cast<std::size_t>(target);
    const std::size_t pos = std::min(target_pos, order.size());
    order.insert(order.begin() + pos, np);
    sync_links();
    renumber();
    return true;
}

void NewsgroupOrder::renumber()
{
    NewsgroupNum num{0};
    for (NewsgroupData *np : order)
    {
        np->m_num = num++;
    }
}

void NewsgroupOrder::sync_links()
{
    first_newsgroup = first();
    last_newsgroup = last();

    NewsgroupData *prev = nullptr;
    for (NewsgroupData *np : order)
    {
        np->m_prev = prev;
        if (prev != nullptr)
        {
            prev->m_next = np;
        }
        prev = np;
    }
    if (prev != nullptr)
    {
        prev->m_next = nullptr;
    }
}

// Sort the newsgroups into the chosen order.
void NewsgroupOrder::sort()
{
    int (*sort_procedure)(const NewsgroupData *np1, const NewsgroupData *np2);

    // If we don't have at least two newsgroups, we're done!
    if (order.size() < 2)
    {
        return;
    }

    switch (g_sel.sort)
    {
    case SS_NATURAL:
    default:
        sort_procedure = newsgroup_order_number;
        break;

    case SS_STRING:
        sort_procedure = newsgroup_order_group_name;
        break;

    case SS_COUNT:
        sort_procedure = newsgroup_order_count;
        break;
    }

    std::sort(order.begin(), order.end(), [sort_procedure](const NewsgroupData *np1, const NewsgroupData *np2)
              { return sort_procedure(np1, np2) < 0; });
    sync_links();
}
