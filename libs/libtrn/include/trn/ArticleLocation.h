/* trn/ArticleLocation.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_ARTICLE_LOCATION_H
#define TRN_ARTICLE_LOCATION_H

#include <config/typedef.h>

struct Article;

// A number can name a prospective, missing, or past-end article. A
// zero-number temporary article can still have a non-null borrowed pointer.
struct ArticleLocation
{
    void next(bool sel_flag, bool rereading);
    void prev(bool sel_flag, bool rereading);
    void first();
    bool next_with_subject();
    bool prev_with_subject();

    ArticleNum num{};
    Article   *art{};
};

inline bool operator==(const ArticleLocation &lhs, const ArticleLocation &rhs)
{
    return lhs.num == rhs.num && lhs.art == rhs.art;
}

inline bool operator!=(const ArticleLocation &lhs, const ArticleLocation &rhs)
{
    return !(lhs == rhs);
}

#endif
