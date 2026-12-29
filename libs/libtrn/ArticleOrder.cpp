/* ArticleOrder.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/ArticleOrder.h>

#include <config/common.h>
#include <config/string_case_compare.h>
#include <trn/cache.h>
#include <trn/ng.h>
#include <trn/rt-page.h>
#include <trn/rt-select.h>
#include <trn/rthread.h>
#include <trn/score.h>
#include <trn/Subject.h>

#include <algorithm>
#include <cstddef>
#include <cstdlib>

static int article_order_date(const Article **art1, const Article **art2)
{
    long eq = (*art1)->m_date - (*art2)->m_date;
    return eq ? eq > 0 ? g_sel.direction : -g_sel.direction : 0;
}

static int article_order_subject(const Article **art1, const Article **art2)
{
    if ((*art1)->m_subj == (*art2)->m_subj)
    {
        return article_order_date(art1, art2);
    }
    return string_case_compare((*art1)->m_subj->stripped_view(), (*art2)->m_subj->stripped_view()) * g_sel.direction;
}

static int article_order_author(const Article **art1, const Article **art2)
{
    int eq = string_case_compare((*art1)->from_view(), (*art2)->from_view());
    return eq ? eq * g_sel.direction : article_order_date(art1, art2);
}

static int article_order_number(const Article **art1, const Article **art2)
{
    const long eq{((*art1)->article_num() - (*art2)->article_num()).value_of()};
    return eq > 0 ? g_sel.direction : -g_sel.direction;
}

static int article_order_groups(const Article **art1, const Article **art2)
{
    long eq;
#ifdef DEBUG
    TRN_ASSERT((*art1)->m_subj != nullptr);
    TRN_ASSERT((*art2)->m_subj != nullptr);
#endif
    if ((*art1)->m_subj == (*art2)->m_subj)
    {
        return article_order_date(art1, art2);
    }
    eq = (*art1)->m_subj->m_date - (*art2)->m_subj->m_date;
    return eq ? eq > 0 ? g_sel.direction : -g_sel.direction : 0;
}

static int article_order_lines(const Article **art1, const Article **art2)
{
    long eq = (*art1)->m_lines - (*art2)->m_lines;
    return eq ? eq > 0 ? g_sel.direction : -g_sel.direction : article_order_date(art1, art2);
}

static int article_order_score(const Article **art1, const Article **art2)
{
    int eq = g_scoring.score_art((*art2)->article_num(), false) - g_scoring.score_art((*art1)->article_num(), false);
    return eq ? eq > 0 ? g_sel.direction : -g_sel.direction : 0;
}

// Sort the articles according to the chosen order.
//
void ArticleOrder::sort(Article *anchor)
{
    int (*sort_procedure)(const Article **art1, const Article **art2);

    build_ptrs();
    if (anchor && (anchor->m_flags & (AF_EXISTS | AF_FAKE)) == AF_EXISTS &&
        std::find(ptr_list.begin(), ptr_list.end(), anchor) == ptr_list.end())
    {
        // Preserve the current position even when the anchor is already read.
        ptr_list.push_back(anchor);
    }

    // If we don't have at least two articles, we're done!
    if (ptr_list.size() < 2)
    {
        return;
    }

    switch (g_sel.sort)
    {
    case SS_DATE:
    default:
        sort_procedure = article_order_date;
        break;

    case SS_STRING:
        sort_procedure = article_order_subject;
        break;

    case SS_AUTHOR:
        sort_procedure = article_order_author;
        break;

    case SS_NATURAL:
        sort_procedure = article_order_number;
        break;

    case SS_GROUPS:
        sort_procedure = article_order_groups;
        break;

    case SS_LINES:
        sort_procedure = article_order_lines;
        break;

    case SS_SCORE:
        sort_procedure = article_order_score;
        break;
    }
    g_sel_page.page_art = nullptr;
    std::qsort(ptr_list.data(), ptr_list.size(), sizeof(Article *),
               reinterpret_cast<int (*)(const void *, const void *)>(sort_procedure));
}

void ArticleOrder::build_ptrs()
{
    ArticleNum count = g_obj_count;
    int        desired_flags = (g_sel.rereading ? AF_EXISTS : (AF_EXISTS | AF_UNREAD));

    ptr = nullptr;
    g_sel_page.page_art = nullptr;
    g_sel_page.next_art = nullptr;
    ptr_list.clear();
    ptr_list.reserve(static_cast<std::size_t>(count.value_of()));
    for (ArticleNum an = g_cache.first(g_abs_first); count; an = g_cache.next(an))
    {
        Article *ap = g_cache.ptr(an);
        if ((ap->m_flags & (AF_EXISTS | AF_UNREAD)) == desired_flags)
        {
            ptr_list.push_back(ap);
            --count;
        }
    }
}
