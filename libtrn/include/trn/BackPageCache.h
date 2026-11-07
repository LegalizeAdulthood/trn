/* trn/BackPageCache.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_BACK_PAGE_CACHE_H
#define TRN_BACK_PAGE_CACHE_H

#include <config/common.h>
#include <config/typedef.h>

// Space conservation section

// To save D space, cut down size of MAXNGTODO and VARYSIZE.
enum
{
    VARY_SIZE = 256 // this makes a block 1024 bytes long in DECville
                    // (used by virtual array routines)
};

// things for doing the 'back page' command

struct BackPageCache
{
    void init();
    void final();

    ArticlePosition vary_read(ArticleLine index);
    void            vary_write(ArticleLine index, ArticlePosition value);

    int             vary_fd{-1};         // virtual array file for storing  file offsets
    ArticlePosition vary_buf[VARY_SIZE]; // current window onto virtual array
    long            old_offset{-1};      // offset to block currently in window
#ifdef DEBUG
    int max_index{-1};
#endif
};

#endif
