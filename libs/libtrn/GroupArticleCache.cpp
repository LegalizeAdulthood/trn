/* GroupArticleCache.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/GroupArticleCache.h>

Article *GroupArticleCache::ptr(ArticleNum an)
{
    auto [it, inserted] = article_list.try_emplace(an, Article{});
    if (inserted)
    {
        it->second.m_num = an;
    }
    return &it->second;
}

bool GroupArticleCache::has_data(ArticleNum an)
{
    return article_list.find(an) != article_list.end();
}

Article *GroupArticleCache::find(ArticleNum an)
{
    if (an > g_last_art)
    {
        return nullptr;
    }
    const auto it = article_list.find(an);
    return it == article_list.end() ? nullptr : &it->second;
}

bool GroupArticleCache::walk(ArticleWalker *callback, int arg)
{
    for (auto &[num, article] : article_list)
    {
        if (callback(article, arg))
        {
            return true;
        }
    }
    return false;
}

ArticleNum GroupArticleCache::first(ArticleNum an)
{
    const auto it = article_list.lower_bound(an);
    return it == article_list.end() ? article_after(g_last_art) : it->first;
}

ArticleNum GroupArticleCache::next(ArticleNum an)
{
    const auto it = article_list.upper_bound(an);
    return it == article_list.end() ? article_after(g_last_art) : it->first;
}

ArticleNum GroupArticleCache::last(ArticleNum an)
{
    auto it = article_list.upper_bound(an);
    if (it == article_list.begin())
    {
        return article_before(g_abs_first);
    }
    --it;
    return it->first;
}

ArticleNum GroupArticleCache::prev(ArticleNum an)
{
    auto it = article_list.lower_bound(an);
    if (it == article_list.begin())
    {
        return article_before(g_abs_first);
    }
    --it;
    return it->first;
}

Article *GroupArticleCache::nextp(Article *ap)
{
    if (ap == nullptr)
    {
        return nullptr;
    }
    const auto it = article_list.upper_bound(ap->article_num());
    return it == article_list.end() ? nullptr : &it->second;
}

void GroupArticleCache::clear()
{
    walk(
        [](Article &article, int)
        {
            article.clear_article();
            return false;
        },
        0);
    article_list.clear();
    cached_ng = nullptr;
}
