/* trn/scan.h
 *
 * (Mostly scan context declarations.)
 */
// This file Copyright 1992,1993 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_SCAN_H
#define TRN_SCAN_H

#include <trn/ArticleScanSession.h>

#include <vector>

// return codes.  First two should be the same as article scan codes
enum
{
    S_QUIT = -1,
    S_ERR = -2,
    S_NOT_FOUND = -3 // command was not found in common scan subset
};

extern ArticleScanSession g_art_scan;

// options
extern int g_s_item_num; // show item numbers by default
extern int g_s_mode_vi;

#endif
