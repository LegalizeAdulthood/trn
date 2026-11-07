/* trn/NewsgroupSearchContext.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_NEWSGROUP_SEARCH_CONTEXT_H
#define TRN_NEWSGROUP_SEARCH_CONTEXT_H

#include <trn/CompiledRegex.h>

#include <string_view>

enum NewsgroupSearchResult
{
    NGS_ABORT = 0,
    NGS_FOUND = 1,
    NGS_INTR = 2,
    NGS_NOT_FOUND = 3,
    NGS_ERROR = 4,
    NGS_DONE = 5
};

struct NewsgroupSearchContext
{
    void                  init();
    bool                  matches(std::string_view line);
    NewsgroupSearchResult search(std::string_view command, bool get_cmd);

    bool          do_empty{}; // search empty newsgroups?
    CompiledRegex compex;
};

#endif
