/* spage.cpp
 *
 */
// This file Copyright 1992 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/spage.h>

#include <config/common.h>
#include <trn/ngdata.h>
#include <trn/rt-util.h> // spinner
#include <trn/samain.h>
#include <trn/scan.h>
#include <trn/scanart.h>
#include <trn/sdisp.h> // for display dimension sizes
#include <trn/size_cast.h>
#include <trn/smisc.h>
#include <trn/sorder.h>

#include <fmt/format.h>

#include <algorithm>
#include <cstdio>

static void s_clean_page();

/* fills a page from current position.
 *   if that fails, backs up for a page.
 *     if that fails, downgrade eligibility requirements and try again
 * returns positive # on normal fill,
 *         negative # on special condition
 *         0 on failure
 */
static void s_clean_page()
{
}
