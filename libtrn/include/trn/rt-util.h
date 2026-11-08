/* trn/rt-util.h
*/
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_RT_UTIL_H
#define TRN_RT_UTIL_H

#include <config/typedef.h>
#include <trn/ProgressDisplay.h>

#include <ctime>
#include <string>
#include <string_view>

struct Article;

extern bool g_bkgnd_spinner;          // -B
extern bool g_unbroken_subjects;      // -u

extern ProgressDisplay g_progress;

struct BulkCommandStatus
{
    void init(int cnt);
    void status(int cnt, int spin);
    int  end(long cnt, std::string_view obj_type);

    int         prior_count{};
    std::time_t prior_now{};
    long        sel{};
    long        start_count{};
    long        missing{};
    int         perform_count{};
    bool        performed_article_loop{};
};

extern BulkCommandStatus g_status;

std::string_view extract_name(std::string_view name);
std::string compress_name(std::string_view name, int max);
std::string compress_from(std::string_view from, int size);
bool        strip_one_re(std::string_view subject, std::string_view &remaining);
bool        subject_has_re(std::string_view subject, std::string_view &remaining);
bool        subject_has_re(std::string_view subject);
std::string compress_subj(const Article *ap, int max);

#endif
