/* trn/ReadingNavigation.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_READING_NAVIGATION_H
#define TRN_READING_NAVIGATION_H

#include <trn/ArticleLocation.h>

struct ReadingNavigation
{
    void commit_current();
    void restore_current()
    {
        target = current;
    }

    ArticleLocation target;  // current or prospective article
    ArticleLocation current; // article currently being read
    ArticleLocation recent;  // previous article for the '-' command
};

#endif
