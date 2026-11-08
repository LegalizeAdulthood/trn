/* ArticleScanSession.cpp
 *
 * Scan initialization/cleanup and context control.
 */
// This file Copyright 1992,1993 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/ArticleScanSession.h>

#include <trn/samisc.h>
#include <trn/smisc.h>

#include <config/common.h>
#include <cstdio>
#include <fmt/format.h>
#include <trn/scan.h>
#include <trn/size_cast.h>
#include <trn/sorder.h>

void ArticleScanSession::init_context(int cnum, ScanContextType type)
{
    if (cnum < 0 || cnum >= size_cast<int>(contexts))
    {
        fmt::print("s_init_context: illegal context number {}!\n", cnum);
        TRN_ASSERT(false);
    }
    ScanContext *p = &contexts[cnum];
    p->type = type;
    p->ent_sort.clear();
    p->ent_sort_max = -1;
    p->ent_sorted_max = -1;
    p->ent_index.clear();
    p->ent_index_max = -1;
    p->page_ents.clear();
    p->top_ent = -1;
    p->bot_ent = -1;
    p->refill = true;
    p->ref_all = true;
    p->ref_top = true;
    p->ref_bot = true;
    p->ref_status = -1;
    p->ref_desc = -1;
    // next ones should be reset later
    p->top_lines = 0;
    p->bot_lines = 0;
    p->status_cols = 0;
    p->cursor_cols = 0;
    p->desc_cols = 0;
    p->item_num_cols = 0;
    p->ptr_page_line = 0;
    p->flags = 0;
}

// allocate a new context number and initialize it
// returns context number
// int type;                     // context type
int ArticleScanSession::new_context(ScanContextType type)
{
    int i;

    // check for deleted contexts
    for (i = 0; i < size_cast<int>(contexts); i++)
    {
        if (contexts[i].type == S_NONE) // deleted context
        {
            break;
        }
    }
    if (i < size_cast<int>(contexts)) // a deleted one was found
    {
        init_context(i, type);
        return i;
    }
    // none deleted, so allocate a new one
    contexts.emplace_back();
    i = size_cast<int>(contexts) - 1;
    init_context(i, type);
    return i;
}

// saves the current context
void ArticleScanSession::save_context()
{
    ScanContext *p = &contexts[cur_context];

    p->type = cur_type;
    p->page_ents = page_ents;

    p->ent_sort_max = ent_sort_max;
    p->ent_sorted_max = ent_sorted_max;
    p->ent_index_max = ent_index_max;

    p->top_ent = top_ent;
    p->bot_ent = bot_ent;
    p->refill = refill;
    p->ref_all = ref_all;
    p->ref_top = ref_top;
    p->ref_bot = ref_bot;
    p->ref_status = ref_status;
    p->ref_desc = ref_desc;

    p->top_lines = top_lines;
    p->bot_lines = bot_lines;
    p->status_cols = status_cols;
    p->cursor_cols = cursor_cols;
    p->desc_cols = desc_cols;
    p->item_num_cols = item_num_cols;
    p->ptr_page_line = ptr_page_line;
    p->flags = flags;
}

// int newcontext;                      // context number to activate
void ArticleScanSession::change_context(int newcontext)
{
    if (newcontext < 0 || newcontext >= size_cast<int>(contexts))
    {
        fmt::print("s_change_context: bad context number {}!\n", newcontext);
        TRN_ASSERT(false);
    }
    cur_context = newcontext;
    ScanContext *p = &contexts[newcontext];
    cur_type = p->type;
    page_ents = p->page_ents;

    ent_sort_max = p->ent_sort_max;
    ent_sorted_max = p->ent_sorted_max;
    ent_index_max = p->ent_index_max;

    top_ent = p->top_ent;
    bot_ent = p->bot_ent;
    refill = p->refill;
    ref_all = p->ref_all;
    ref_top = p->ref_top;
    ref_bot = p->ref_bot;
    ref_status = p->ref_status;
    ref_desc = p->ref_desc;
    // next ones should be reset later
    top_lines = p->top_lines;
    bot_lines = p->bot_lines;
    status_cols = p->status_cols;
    cursor_cols = p->cursor_cols;
    desc_cols = p->desc_cols;
    item_num_cols = p->item_num_cols;
    ptr_page_line = p->ptr_page_line;
    flags = p->flags;
}

// int cnum;             // context number to delete
void ArticleScanSession::delete_context(int cnum)
{
    if (cnum < 0 || cnum >= size_cast<int>(contexts))
    {
        fmt::print("s_delete_context: illegal context number {}!\n", cnum);
        TRN_ASSERT(false);
    }
    if (cnum == cur_context)
    {
        order_clean();
    }
    else
    {
        contexts[cnum].ent_sort.clear();
        contexts[cnum].ent_sort_max = -1;
        contexts[cnum].ent_sorted_max = -1;
        contexts[cnum].ent_index.clear();
        contexts[cnum].ent_index_max = -1;
        contexts[cnum].page_ents.clear();
    }
    // mark the context as empty
    contexts[cnum].type = S_NONE;
}

// sort offset--used so that the 1-offset algorithm is clear even
// though the array is 0-offset.
//
#define SOFF(a) ((a) - 1)

ScanContext &ArticleScanSession::current_context()
{
    return contexts[cur_context];
}

std::vector<long> &ArticleScanSession::ent_sort()
{
    return current_context().ent_sort;
}

std::vector<long> &ArticleScanSession::ent_index()
{
    return current_context().ent_index;
}

void ArticleScanSession::save_order_bounds()
{
    ScanContext &context = current_context();
    context.ent_sort_max = ent_sort_max;
    context.ent_sorted_max = ent_sorted_max;
    context.ent_index_max = ent_index_max;
}

// Comparison retains scan-mode dispatch through s_compare.
// Uses a heapsort algorithm with the heap readjustment inlined.
void ArticleScanSession::sort_basic()
{
    int t1;
    int j;

    int n = ent_sort_max + 1;
    if (n < 1)
    {
        return; // nothing to sort
    }

    for (int i = n / 2; i >= 1; i--)
    {
        // begin heap readjust
        t1 = ent_sort()[SOFF(i)];
        j = 2 * i;
        while (j <= n)
        {
            if (j < n //
                && s_compare(ent_sort()[SOFF(j)], ent_sort()[SOFF(j + 1)]) < 0)
            {
                j++;
            }
            if (s_compare(t1, ent_sort()[SOFF(j)]) > 0)
            {
                break; // out of while loop
            }
            ent_sort()[SOFF(j / 2)] = ent_sort()[SOFF(j)];
            j = j * 2;
        } // while
        ent_sort()[SOFF(j / 2)] = t1;
        // end heap readjust
    } // for

    for (int i = n - 1; i >= 1; i--)
    {
        t1 = ent_sort()[SOFF(i + 1)];
        ent_sort()[SOFF(i + 1)] = ent_sort()[SOFF(1)];
        ent_sort()[SOFF(1)] = t1;
        // begin heap readjust
        j = 2;
        while (j <= i)
        {
            if (j < i //
                && s_compare(ent_sort()[SOFF(j)], ent_sort()[SOFF(j + 1)]) < 0)
            {
                j++;
            }
            if (s_compare(t1, ent_sort()[SOFF(j)]) > 0)
            {
                break; // out of while
            }
            ent_sort()[SOFF(j / 2)] = ent_sort()[SOFF(j)];
            j = j * 2;
        } // while
        ent_sort()[SOFF(j / 2)] = t1;
        // end heap readjust
    } // for
    // end of heapsort
}

void ArticleScanSession::sort()
{
#ifdef UNDEF
    std::qsort((void *) ent_sort().data(), (ent_sort_max) + 1, sizeof(long), s_compare);
#endif
    sort_basic();
    ent_sorted_max = ent_sort_max; // whole array is now sorted
    order_changed = false;
    // rebuild the indexes
    for (long i = 0; i <= ent_sort_max; i++)
    {
        ent_index()[ent_sort()[i]] = i;
    }
    save_order_bounds();
}

void ArticleScanSession::order_clean()
{
    ent_sort().clear();
    ent_index().clear();

    ent_sort_max = -1;
    ent_sorted_max = -1;
    ent_index_max = -1;
    save_order_bounds();
}

// adds the entry number to the current context
void ArticleScanSession::order_add(long ent)
{
    if (ent >= 0 && ent < size_cast<long>(ent_index()) && ent_index()[ent] >= 0)
    {
        return; // entry is already in the list
    }

    // add entry to end of sorted list
    ent_sort().push_back(ent);
    ent_sort_max = size_cast<long>(ent_sort()) - 1;

    // grow index list if needed
    if (ent >= size_cast<long>(ent_index()))
    {
        const long new_size = (ent / 100 + 1) * 100 + 1; // round up
        ent_index().resize(new_size, -1);                // -1 == not a legal entry
        ent_index_max = size_cast<long>(ent_index()) - 1;
    }
    ent_index()[ent] = ent_sort_max;
    order_changed = true;
    save_order_bounds();
}

long ArticleScanSession::prev(long ent)
{
    if (ent < 0 || ent > ent_index_max || ent_sorted_max < 0)
    {
        return 0;
    }
    if (order_changed)
    {
        sort();
    }
    long tmp = ent_index()[ent];
    if (tmp <= 0)
    {
        return 0;
    }
    return ent_sort()[tmp - 1];
}

long ArticleScanSession::next(long ent)
{
    if (ent < 0 || ent > ent_index_max || ent_sorted_max < 0)
    {
        return 0;
    }
    if (order_changed)
    {
        sort();
    }
    long tmp = ent_index()[ent];
    if (tmp < 0 || tmp == ent_sorted_max)
    {
        return 0;
    }
    return ent_sort()[tmp + 1];
}

// Eligibility retains scan-mode dispatch through s_eligible.
// given an entry, returns previous eligible entry
// returns 0 if no previous eligible entry
long ArticleScanSession::prev_elig(long a)
{
    while ((a = prev(a)) != 0)
    {
        if (s_eligible(a))
        {
            return a;
        }
    }
    return 0L;
}

// given an entry, returns next eligible entry
// returns 0 if no next eligible entry
long ArticleScanSession::next_elig(long a)
{
    while ((a = next(a)) != 0)
    {
        if (s_eligible(a))
        {
            return a;
        }
    }
    return 0L;
}

long ArticleScanSession::first()
{
    if (order_changed)
    {
        sort();
    }
    if (ent_sorted_max < 0)
    {
        return 0;
    }
    return ent_sort()[0];
}

long ArticleScanSession::last()
{
    if (order_changed)
    {
        sort();
    }
    if (ent_sorted_max < 0)
    {
        return 0;
    }
    return ent_sort()[ent_sorted_max];
}
