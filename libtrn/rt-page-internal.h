/* rt-page-internal.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_RT_PAGE_INTERNAL_H
#define TRN_RT_PAGE_INTERNAL_H

struct Subject;

int count_subject_lines(const Subject *subj, int *selptr);
int count_thread_lines(const Subject *subj, int *selptr);

#endif
