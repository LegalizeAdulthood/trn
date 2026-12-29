/* rt-wumpus-private.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_RT_WUMPUS_PRIVATE_H
#define TRN_RT_WUMPUS_PRIVATE_H

#include <trn/ThreadTreeView.h>

struct TreeRenderState
{
    int         first_depth{};
    int         max_depth{};
    int         first_line{};
    int         max_line{};
    int         line_num{};
    int         node_line_count{};
    bool        node_on_line{};
    bool        stop_at_max_depth{};
    std::string line;
    std::string prefix;
    TreeLines   lines;
};

TreeLines render_tree_lines(Article *article, TreeRenderState &render);

#endif
