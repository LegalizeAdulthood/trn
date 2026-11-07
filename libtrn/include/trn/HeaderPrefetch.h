/* trn/HeaderPrefetch.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_HEADER_PREFETCH_H
#define TRN_HEADER_PREFETCH_H

#include <config/common.h>

#ifdef PENDING
struct HeaderPrefetch
{
    bool cache_subjects();

    // TODO: private
    bool cache_xrefs();

    ArticleNum subj_to_get{};
    ArticleNum xref_to_get{};
};
#endif

#endif
