/* ArticleLocation.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/ArticleLocation.h>

#include <internal/rthread-internal.h>

#include <trn/Article.h>
#include <trn/cache.h>
#include <trn/ngdata.h>
#include <trn/rt-select.h>
#include <trn/rthread.h>
#include <trn/Subject.h>

void ArticleLocation::first()
{
    num = article_after(g_last_art);
    art = nullptr;
    next(g_sel.selected_only, false);
    if (num > g_last_art && g_cache.last_cached < g_last_art)
    {
        num = g_first_art;
    }
}

// Move to the next article, wrapping from thread to thread.
// If sel_flag is true, only stops at selected articles.
// If rereading is false, only stops at unread articles.
//
void ArticleLocation::next(bool sel_flag, bool rereading)
{
    Article *ap = art;
    int      subj_mask = (rereading ? 0 : SF_VISIT);

    // Use the explicit article-order if it exists
    if (!g_art_order.ptr_list.empty())
    {
        Article **limit = g_art_order.end();
        if (!ap)
        {
            g_art_order.ptr = g_art_order.begin() - 1;
        }
        else if (!g_art_order.ptr || *g_art_order.ptr != ap)
        {
            for (g_art_order.ptr = g_art_order.begin(); g_art_order.ptr < limit; g_art_order.ptr++)
            {
                if (*g_art_order.ptr == ap)
                {
                    break;
                }
            }
        }
        do
        {
            if (++g_art_order.ptr >= limit)
            {
                break;
            }
            ap = *g_art_order.ptr;
        } while ((!rereading && !(ap->m_flags & AF_UNREAD)) || (sel_flag && !(ap->m_flags & AF_SEL)));
        if (g_art_order.ptr < limit)
        {
            num = (*g_art_order.ptr)->article_num();
            art = *g_art_order.ptr;
        }
        else
        {
            num = article_after(g_last_art);
            art = nullptr;
            g_art_order.ptr = g_art_order.begin();
        }
        return;
    }

    // Use subject- or thread-order when possible
    if (g_threaded_group || g_search_ahead)
    {
        Subject *sp;
        if (ap)
        {
            sp = ap->m_subj;
        }
        else
        {
            sp = next_subject((Subject *) nullptr, subj_mask);
        }
        if (!sp)
        {
            goto num_inc;
        }
        do
        {
            if (ap)
            {
                ap = ap->next_article();
            }
            else
            {
                ap = sp->first_art();
            }
            while (!ap)
            {
                sp = next_subject(sp, subj_mask);
                if (!sp)
                {
                    break;
                }
                ap = sp->first_art();
            }
        } while (ap && ((!rereading && !(ap->m_flags & AF_UNREAD)) || (sel_flag && !(ap->m_flags & AF_SEL))));
        art = ap;
        if (art != nullptr)
        {
            num = ap->article_num();
        }
        else
        {
            if (num <= g_cache.last_cached)
            {
                num = article_after(g_cache.last_cached);
            }
            else
            {
                ++num;
            }
            if (num <= g_last_art)
            {
                art = g_cache.ptr(num);
            }
            else
            {
                num = article_after(g_last_art);
            }
        }
        return;
    }

    // Otherwise, just increment through the art numbers
num_inc:
    if (!ap)
    {
        num = article_before(g_first_art);
    }
    while (true)
    {
        num = g_cache.next(num);
        if (num > g_last_art)
        {
            num = article_after(g_last_art);
            ap = nullptr;
            break;
        }
        ap = g_cache.ptr(num);
        if (!(ap->m_flags & AF_EXISTS))
        {
            ap->one_less();
        }
        else if ((rereading || (ap->m_flags & AF_UNREAD)) && (!sel_flag || (ap->m_flags & AF_SEL)))
        {
            break;
        }
    }
    art = ap;
}

// Move to the previous article, wrapping from thread to thread.
// If sel_flag is true, only stops at selected articles.
// If rereading is false, only stops at unread articles.
//
void ArticleLocation::prev(bool sel_flag, bool rereading)
{
    Article *ap = art;
    int      subj_mask = (rereading ? 0 : SF_VISIT);

    // Use the explicit article-order if it exists
    if (!g_art_order.ptr_list.empty())
    {
        Article **limit = g_art_order.end();
        if (!ap)
        {
            g_art_order.ptr = limit;
        }
        else if (!g_art_order.ptr || *g_art_order.ptr != ap)
        {
            for (g_art_order.ptr = g_art_order.begin(); g_art_order.ptr < limit; g_art_order.ptr++)
            {
                if (*g_art_order.ptr == ap)
                {
                    break;
                }
            }
        }
        Article **previous = g_art_order.ptr;
        while (previous != g_art_order.begin())
        {
            ap = *--previous;
            if ((rereading || (ap->m_flags & AF_UNREAD)) && (!sel_flag || (ap->m_flags & AF_SEL)))
            {
                g_art_order.ptr = previous;
                num = ap->article_num();
                art = ap;
                return;
            }
        }
        num = article_before(g_abs_first);
        art = nullptr;
        return;
    }

    // Use subject- or thread-order when possible
    if (g_threaded_group || g_search_ahead)
    {
        Subject *sp;
        if (ap)
        {
            sp = ap->m_subj;
        }
        else
        {
            sp = prev_subject((Subject *) nullptr, subj_mask);
        }
        if (!sp)
        {
            goto num_dec;
        }
        do
        {
            if (ap)
            {
                ap = ap->prev_article();
            }
            else
            {
                ap = sp->last_art();
            }
            while (!ap)
            {
                sp = prev_subject(sp, subj_mask);
                if (!sp)
                {
                    break;
                }
                ap = sp->last_art();
            }
        } while (ap && ((!rereading && !(ap->m_flags & AF_UNREAD)) || (sel_flag && !(ap->m_flags & AF_SEL))));
        art = ap;
        if (art != nullptr)
        {
            num = ap->article_num();
        }
        else
        {
            num = article_before(g_abs_first);
        }
        return;
    }

    // Otherwise, just decrement through the art numbers
num_dec:
    while (true)
    {
        num = g_cache.prev(num);
        if (num < g_abs_first)
        {
            num = article_before(g_abs_first);
            ap = nullptr;
            break;
        }
        ap = g_cache.ptr(num);
        if (!(ap->m_flags & AF_EXISTS))
        {
            ap->one_less();
        }
        else if ((rereading || (ap->m_flags & AF_UNREAD)) && (!sel_flag || (ap->m_flags & AF_SEL)))
        {
            break;
        }
    }
    art = ap;
}

// Find the next article location with the same subject as this one. Returns
// false if no such article exists.
//
bool ArticleLocation::next_with_subject()
{
    Article *ap = art;

    if (!ap)
    {
        return false;
    }

    do
    {
        ap = ap->m_subj_next;
        if (!ap)
        {
            if (!num)
            {
                num = g_first_art;
            }
            return false;
        }
    } while (!all_bits(ap->m_flags, AF_EXISTS | AF_UNREAD) || (g_sel.selected_only && !(ap->m_flags & AF_SEL)));
    num = ap->article_num();
    art = ap;
    g_search_ahead = ArticleNum{-1};
    return true;
}

// Find the previous article location with the same subject as this one. Returns
// false if no such article exists.
//
bool ArticleLocation::prev_with_subject()
{
    Article *ap = art;

    if (!ap)
    {
        return false;
    }

    do
    {
        Article *ap2 = ap->m_subj->m_articles;
        if (ap2 == ap)
        {
            ap = nullptr;
        }
        else
        {
            while (ap2 && ap2->m_subj_next != ap)
            {
                ap2 = ap2->m_subj_next;
            }
            ap = ap2;
        }
        if (!ap)
        {
            if (!num)
            {
                num = g_last_art;
            }
            return false;
        }
    } while (!(ap->m_flags & AF_EXISTS) || (g_sel.selected_only && !(ap->m_flags & AF_SEL)));
    num = ap->article_num();
    art = ap;
    return true;
}
