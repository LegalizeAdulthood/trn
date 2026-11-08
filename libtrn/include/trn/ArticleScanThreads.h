/* trn/ArticleScanThreads.h
 *
 */
// This file Copyright 1992,1995 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_ARTICLE_SCAN_THREADS_H
#define TRN_ARTICLE_SCAN_THREADS_H

#include <string>
#include <unordered_map>

struct ArticleScanThreads
{
    void init_threads();
    long subj_thread(long e);

    // TODO: private
    long get_subj_thread(long e);

    long                                  num_threads{};
    std::unordered_map<std::string, long> thread_nums;
};

#endif
