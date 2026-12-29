/* HeaderPrefetch.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/HeaderPrefetch.h>

#ifdef PENDING
#include <trn/cache.h>
#include <trn/datasrc.h>
#include <trn/head.h>
#include <trn/ng.h>
#include <trn/rt-util.h>
#include <trn/terminal.h>

bool HeaderPrefetch::cache_subjects()
{
    ArticleNum an;

    if (subj_to_get > g_last_art)
    {
        return true;
    }
    g_progress.set_spin(SPIN_BACKGROUND);
    for (an = g_cache.first(subj_to_get); an <= g_last_art; an = g_cache.next(an))
    {
        if (input_pending())
        {
            break;
        }

        if (g_cache.unread(an))
        {
            prefetch_subj(an);
        }
    }
    subj_to_get = an;
    return subj_to_get > g_last_art;
}

bool HeaderPrefetch::cache_xrefs()
{
    ArticleNum an;

    if (g_olden_days || (g_data_source->m_flags & DF_NO_XREFS) || xref_to_get > g_last_art)
    {
        return true;
    }
    g_progress.set_spin(SPIN_BACKGROUND);
    for (an = g_cache.first(xref_to_get); an <= g_last_art; an = g_cache.next(an))
    {
        if (input_pending())
        {
            break;
        }
        if (g_cache.unread(an))
        {
            prefetch_xref(an);
        }
    }
    xref_to_get = an;
    return xref_to_get > g_last_art;
}
#endif
