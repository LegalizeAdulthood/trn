/* trn/SelectorPage.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_SELECTOR_PAGE_H
#define TRN_SELECTOR_PAGE_H

#include <trn/addng.h>
#include <trn/OptionEditSession.h>
#include <trn/univ.h>

#include <string>

struct Article;
struct Multirc;
struct NewsgroupData;
struct Subject;
struct UniversalItem;

enum : bool
{
    PRESERVE_PAGE = false,
    FILL_LAST_PAGE = true
};

enum
{
    MAX_SEL = 99
};

union Selection
{
    Article       *ap;
    Subject       *sp;
    AddGroupIndex  gp;
    Multirc       *mp;
    NewsgroupData *np;
    UniversalItem *un;
    OptionIndex    op;
};

struct SelectionItem
{
    Selection u;
    int       line;
    int       sel;
};

struct SelectorPage
{
    SelectionItem      items[MAX_SEL]{};
    int                total_obj_cnt{};
    int                prior_obj_cnt{};
    int                page_obj_cnt{};
    int                page_item_cnt{};
    Article          **page_art{};
    Article          **next_art{};
    Article           *last_art{};
    Subject           *page_subj{};
    Subject           *next_subj{};
    Subject           *last_subj{};
    int                max_line_cnt{};
    int                max_per_page{};
    int                next_op{};
    int                item_index{};
    int                last_line{};
    bool               at_end{};
    std::string        chars;
    NewsgroupData     *page_ngd{};
    NewsgroupData     *next_ngd{};
    AddGroupIndex      page_grp{};
    AddGroupIndex      next_grp{};
    Multirc           *page_mrc{};
    Multirc           *next_mrc{};
    int                page_op{};
    UniversalItemIndex page_univ_index{};
    UniversalItemIndex next_univ_index{};

    bool first_page();
    bool prev_page();
    bool last_page();
    bool next_page();

    // TODO: private
    void init();
    int  find_line(int y);
};

#endif
