/* trn/GroupArticleCache.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_GROUP_ARTICLE_CACHE_H
#define TRN_GROUP_ARTICLE_CACHE_H

#include <config/typedef.h>
#include <trn/Article.h>
#include <trn/ngdata.h>

#include <ctime>
#include <map>

using ArticleWalker = bool(Article &article, int arg);

struct GroupArticleCache
{
    Article   *ptr(ArticleNum an);
    bool       has_data(ArticleNum an);
    Article   *find(ArticleNum an);
    bool       walk(ArticleWalker *callback, int arg);
    ArticleNum first(ArticleNum an);
    ArticleNum next(ArticleNum an);
    ArticleNum last(ArticleNum an);
    ArticleNum prev(ArticleNum an);
    Article   *nextp(Article *ap);
    void       clear();

    bool exists(ArticleNum an)
    {
        return ptr(an)->m_flags & AF_EXISTS;
    }
    bool unread(ArticleNum an)
    {
        return ptr(an)->m_flags & AF_UNREAD;
    }
    bool was_read(ArticleNum an)
    {
        return !has_data(an) || !unread(an);
    }
    bool is_available(ArticleNum an)
    {
        return an <= g_last_art && has_data(an) && exists(an);
    }
    bool is_unavailable(ArticleNum an)
    {
        return !is_available(an);
    }
    bool scored(ArticleNum an)
    {
        return ptr(an)->m_score_flags & SFLAG_SCORED;
    }

    std::map<ArticleNum, Article> article_list;
    ArticleNum                    first_cached{};
    ArticleNum                    last_cached{};
    bool                          cached_all_in_range{};
    NewsgroupData                *cached_ng{};
    std::time_t                   cached_time{};
};

#endif
