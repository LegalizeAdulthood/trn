/* scan.cpp
 *
 * Scan initialization/cleanup and context control.
 */
// This file Copyright 1992 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/scan.h>

// TODO: make a scontext file for the scan context stuff.

ArticleScanSession g_art_scan{};

// options
int g_s_item_num{true}; // show item numbers by default
int g_s_mode_vi{};
