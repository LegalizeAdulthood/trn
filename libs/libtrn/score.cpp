/* score.cpp
 *
 */
// This file Copyright 1992 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/score.h>

ScoringSession g_scoring;
bool       g_score_new_first{};      // changes order of sorting (artnum comparison) when scores are equal

// consider having this return a flag (is finished/is not finished)
