/* scan.cpp
 *
 * Scan initialization/cleanup and context control.
 */
// This file Copyright 1992 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/scan.h>

#include <config/common.h>
#include <trn/size_cast.h>
#include <trn/sorder.h>

#include <fmt/format.h>

#include <cstdio>

// TODO: make a scontext file for the scan context stuff.

ArticleScanSession g_art_scan{};

// options
int g_s_item_num{true}; // show item numbers by default
int g_s_mode_vi{};

static void s_clean_contexts();

// implement later?
static void s_clean_contexts()
{
}
