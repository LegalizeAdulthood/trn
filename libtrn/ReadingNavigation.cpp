/* ReadingNavigation.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/ReadingNavigation.h>

void ReadingNavigation::commit_current()
{
    recent = current; // remember last article (for '-')
    current = target; // set current article
}
