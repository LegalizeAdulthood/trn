/* sorder.cpp
 *
 * scan ordering
 */
// This file Copyright 1993 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/sorder.h>

#include <config/common.h>
#include <trn/samisc.h>
#include <trn/scan.h>
#include <trn/size_cast.h>
#include <trn/smisc.h>

#ifdef UNDEF
// pointers to the two entries to be compared
int s_compare(long *a, long *b)
{
    switch (g_art_scan.cur_type)
    {
    case S_ART:
        return sa_compare(*a,*b);

    default:
        return *a - *b;
    }
}
#endif

// the two entry numbers to be compared
int s_compare(long a, long b)
{
    switch (g_art_scan.cur_type)
    {
    case S_ART:
        return sa_compare(a,b);

    default:
        return a - b;
    }
}
