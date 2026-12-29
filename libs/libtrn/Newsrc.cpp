/* Newsrc.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/Newsrc.h>

void Newsrc::mark_changed()
{
    flags |= RF_RC_CHANGED;
}
