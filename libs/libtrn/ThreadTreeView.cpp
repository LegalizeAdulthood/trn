/* ThreadTreeView.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/ThreadTreeView.h>

#include "rt-wumpus-private.h"

#include <algorithm>
#include <cctype>
#include <config/common.h>
#include <cstddef>
#include <cstdio>
#include <fmt/format.h>
#include <limits>
#include <string>
#include <string_view>
#include <trn/artio.h>
#include <trn/artstate.h>
#include <trn/backpage.h>
#include <trn/cache.h>
#include <trn/charsubst.h>
#include <trn/color.h>
#include <trn/head.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rt-select.h>
#include <trn/rt-wumpus.h>
#include <trn/rthread.h>
#include <trn/string-algos.h>
#include <trn/Subject.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/utf.h>
#include <trn/util.h>
#include <vector>

// Prepare tree display for inclusion in the article header.
void ThreadTreeView::init()
{
    Article *thread;

    lines.clear();
    max_line = -1;

    if (!(article = g_nav.current.art) || !article->m_subj)
    {
        return;
    }
    if (!(thread = article->m_subj->m_thread))
    {
        return;
    }
    // Enumerate our subjects for display
    Subject *sp = thread->m_subj;
    int      num = 0;
    do
    {
        sp->m_misc = num++;
        sp = sp->m_thread_link;
    } while (sp != thread->m_subj);

    max_depth = 0;
    max_line = 0;
    my_depth = 0;
    my_line = 0;
    find_depth(thread, 0);

    if (max_depth <= 5)
    {
        first_depth = 0;
    }
    else
    {
        if (my_depth + 2 > max_depth)
        {
            first_depth = max_depth - 5;
        }
        else
        {
            first_depth = my_depth - 3;
            first_depth = std::max(first_depth, 0);
        }
        max_depth = first_depth + 5;
    }
    if (--max_line < g_max_tree_lines)
    {
        first_line = 0;
    }
    else
    {
        if (my_line + g_max_tree_lines / 2 > max_line)
        {
            first_line = max_line - (g_max_tree_lines - 1);
        }
        else
        {
            first_line = my_line - (g_max_tree_lines - 1) / 2;
            first_line = std::max(first_line, 0);
        }
        max_line = first_line + g_max_tree_lines - 1;
    }

    TreeRenderState render;
    render.first_depth = first_depth;
    render.max_depth = max_depth;
    render.first_line = first_line;
    render.max_line = max_line;
    lines = render_tree_lines(thread, render);
    first_line = render.first_line;

    max_depth = (max_depth - first_depth + 1) * 5; // turn depth into char width
    max_line -= first_line;                        // turn max_line into count
    // shorten tree if lower lines aren't visible
    if (render.node_line_count < max_line)
    {
        max_line = render.node_line_count + 1;
    }
}

// A recursive routine to find the maximum tree extents and where we are.
void ThreadTreeView::find_depth(Article *article, int depth)
{
    max_depth = std::max(depth, max_depth);
    while (true)
    {
        if (article == article)
        {
            my_depth = depth;
            my_line = max_line;
        }
        if (article->m_child1)
        {
            find_depth(article->m_child1, depth + 1);
        }
        else
        {
            max_line++;
        }
        if (!(article = article->m_sibling))
        {
            break;
        }
    }
}

Article *ThreadTreeView::get_artp(int x, int y)
{
    if (!article || !article->m_subj)
    {
        return nullptr;
    }
    Article *ap = article->m_subj->m_thread;
    x -= g_tc_COLS - 1 - max_depth;
    if (x < 0 || y > max_line || !ap)
    {
        return nullptr;
    }
    x = (x - (x == max_depth)) / 5 + first_depth;
    find_artp_y = y + first_line;
    ap = find_artp(ap, x);
    return ap;
}

// A recursive routine to find the maximum tree extents and where we are.
Article *ThreadTreeView::find_artp(Article *article, int x)
{
    while (true)
    {
        if (!x && !find_artp_y)
        {
            return article;
        }
        if (article->m_child1)
        {
            Article *ap = find_artp(article->m_child1, x - 1);
            if (ap)
            {
                return ap;
            }
        }
        else if (!find_artp_y--)
        {
            return nullptr;
        }
        if (!(article = article->m_sibling))
        {
            break;
        }
    }
    return nullptr;
}
