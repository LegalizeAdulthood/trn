// This file Copyright 1992 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson
/* trn/score.h
 *
 */
#ifndef TRN_SCORE_H
#define TRN_SCORE_H

#include <config/typedef.h>
#include <trn/ScoringSession.h>

#include <string_view>

extern ScoringSession g_scoring;
extern bool       g_score_new_first; // changes order of sorting (artnum comparison) when scores are equal

#endif
