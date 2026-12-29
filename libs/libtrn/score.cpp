/* score.cpp
 *
 */
// This file Copyright 1992 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/score.h>

#include <config/common.h>
#include <trn/artio.h> // for g_openart var.
#include <trn/bits.h>
#include <trn/cache.h>
#include <trn/ng.h> // m_target.m_number
#include <trn/ngdata.h>
#include <trn/rt-util.h> // spinner
#include <trn/samisc.h>
#include <trn/scan.h>
#include <trn/scanart.h>
#include <trn/score-easy.h> // interactive menus and such
#include <trn/scorefile.h>
#include <trn/scoresave.h>
#include <trn/sorder.h>
#include <trn/string-algos.h>
#include <trn/terminal.h> // input_pending()

#include <fmt/format.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <string_view>

ScoringSession g_scoring;
bool       g_score_new_first{};      // changes order of sorting (artnum comparison) when scores are equal

// consider having this return a flag (is finished/is not finished)
