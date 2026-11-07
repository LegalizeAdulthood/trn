/* trn/ArticleOrder.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_ARTICLE_ORDER_H
#define TRN_ARTICLE_ORDER_H

#include <vector>

struct Article;

struct ArticleOrder
{
    void sort(Article *anchor = nullptr);

    Article **begin()
    {
        return ptr_list.data();
    }

    Article **end()
    {
        return ptr_list.data() + ptr_list.size();
    }

    // TODO: private
    void build_ptrs();

    std::vector<Article *> ptr_list; // the article-selector creates this
    Article              **ptr{};    // ditto -- used for article order
};

#endif
