/* ArticleScanThreads.cpp
 *
 */
// This file Copyright 1992 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/ArticleScanThreads.h>

#include <config/common.h>
#include <string>
#include <trn/cache.h>
#include <trn/sadesc.h> // sa_desc_subject()
#include <trn/samisc.h>
#include <trn/sathread.h>
#include <trn/scan.h>
#include <trn/sorder.h>
#include <unordered_map>

void ArticleScanThreads::init_threads()
{
    num_threads = 0;
    thread_nums.clear();
}

long ArticleScanThreads::subj_thread(long e)
{
    return g_sa_ents[e].subj_thread_num ? g_sa_ents[e].subj_thread_num : get_subj_thread(e);
}

// called only if the macro didn't find a value
// XXX: dependent on hash feature that data.dat_len is not used in
// the default comparison function, so it can be used for a number.
// later: write a custom comparison function.
//
// long e;                       // entry number
long ArticleScanThreads::get_subj_thread(long e)
{
    bool old_untrim = g_untrim_cache;
    g_untrim_cache = true;
    std::string subject = sa_desc_subject(e);
    g_untrim_cache = old_untrim;

    if (subject.empty())
    {
        return -2;
    }
    if (subject.size() >= 2 && subject[0] == '>' && subject[1] == ' ')
    {
        subject.erase(0, 2);
    }

    const auto existing = thread_nums.find(subject);
    if (existing != thread_nums.end())
    {
        return existing->second;
    }
    num_threads++;
    thread_nums.emplace(subject, num_threads);
    g_sa_ents[e].subj_thread_num = num_threads;
    return num_threads;
}
