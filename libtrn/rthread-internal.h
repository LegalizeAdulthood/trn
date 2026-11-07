/* rthread-internal.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_RTHREAD_INTERNAL_H
#define TRN_RTHREAD_INTERNAL_H

struct Subject;

Subject *prev_subject(Subject *sp, int subj_mask);

#endif
