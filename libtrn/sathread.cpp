/* sathread.cpp
 *
 */
// This file Copyright 1992 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/sathread.h>

#include <config/common.h>
#include <trn/cache.h>
#include <trn/sadesc.h> // sa_desc_subject()
#include <trn/samisc.h>
#include <trn/scan.h>
#include <trn/sorder.h>

#include <string>
#include <unordered_map>

ArticleScanThreads g_sa_threads;

int sa_subj_thread_count(long a)
{
    int  count = 1;
    long b = a;

    while ((b = sa_subj_thread_next(b)) != 0)
    {
        if (sa_basic_elig(b))
        {
            count++;
        }
    }
    return count;
}

// returns basic_elig previous subject thread
long sa_subj_thread_prev(long a)
{
    int j;

    int i = g_sa_threads.subj_thread(a);
    while ((a = g_art_scan.prev(a)) != 0)
    {
        if (!sa_basic_elig(a))
        {
            continue;
        }
        if (!(j = g_sa_ents[a].subj_thread_num))
        {
            j = g_sa_threads.subj_thread(a);
        }
        if (i == j)
        {
            return a;
        }
    }
    return 0L;
}

long sa_subj_thread_next(long a)
{
    int j;

    int i = g_sa_threads.subj_thread(a);
    while ((a = g_art_scan.next(a)) != 0)
    {
        if (!sa_basic_elig(a))
        {
            continue;
        }
        if (!(j = g_sa_ents[a].subj_thread_num))
        {
            j = g_sa_threads.subj_thread(a);
        }
        if (i == j)
        {
            return a;
        }
    }
    return 0L;
}
