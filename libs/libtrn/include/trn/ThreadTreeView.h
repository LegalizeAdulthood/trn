/* trn/ThreadTreeView.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_THREAD_TREE_VIEW_H
#define TRN_THREAD_TREE_VIEW_H

#include <string>
#include <vector>

struct Article;

using TreeLines = std::vector<std::string>;

struct ThreadTreeView
{
    void     init();
    Article *get_artp(int x, int y);

    Article  *article{};
    int       max_depth{};
    int       max_line{-1}; // TODO: ArticleLine?
    int       first_depth{};
    int       first_line{};
    int       my_depth{};
    int       my_line{};
    int       header_indent{};
    TreeLines lines{};
    int       find_artp_y{};

    // TODO: private
    void     find_depth(Article *article, int depth);
    Article *find_artp(Article *article, int x);
};

#endif
