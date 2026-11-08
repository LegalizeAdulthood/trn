/* NewsgroupPageStateTest.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TEST_SUPPORT_NEWSGROUP_PAGE_STATE_TEST_H
#define TEST_SUPPORT_NEWSGROUP_PAGE_STATE_TEST_H

#include <trn/datasrc.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rcstuff.h>
#include <trn/rt-page.h>
#include <trn/rthread.h>
#include <trn/terminal.h>
#include <trn/trn.h>

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace test_support
{

class NewsgroupPageStateTest : public testing::Test
{
protected:
    void                     SetUp() override;
    void                     TearDown() override;
    void                     set_read_scope(bool rereading);
    NewsgroupData           &add_group(std::string_view name, ArticleUnread unread, NewsgroupFlags flags = NF_NONE);
    void                     initialize_page();
    std::vector<std::string> groups_with_flag(NewsgroupFlags flag) const;

private:
    std::vector<NewsgroupData> m_groups;
    NewsgroupOrder             m_old_order{std::move(g_ng_order)};
    NewsgroupData             *m_old_page{g_sel_page.page_ngd};
    NewsgroupData             *m_old_next{g_sel_page.next_ngd};
    NewsgroupNum               m_old_count{g_newsgroup_count};
    ArticleUnread              m_old_minimum{g_newsgroup_min_to_read};
    ArticleUnread              m_old_selected{g_selected_count};
    ArticleNum                 m_old_objects{g_obj_count};
    SelectionMode              m_old_mode{g_sel.mode};
    SelectionSortMode          m_old_sort{g_sel.sort};
    int                        m_old_direction{g_sel.direction};
    AddGroupFlags              m_old_mask{g_sel.mask};
    bool                       m_old_rereading{g_sel.rereading};
    bool                       m_old_exclusive{g_sel.exclusive};
    bool                       m_old_paranoid{g_paranoid};
    bool                       m_old_verbose{g_verbose};
    int                        m_old_total{g_sel_page.total_obj_cnt};
    int                        m_old_prior{g_sel_page.prior_obj_cnt};
    int                        m_old_page_objects{g_sel_page.page_obj_cnt};
    int                        m_old_page_items{g_sel_page.page_item_cnt};
    int                        m_old_item_index{g_sel_page.item_index};
    int                        m_old_term_line{g_term_line};
    int                        m_old_lines{g_tc_LINES};
    int                        m_old_columns{g_tc_COLS};
    int                        m_old_mouse_width{g_mouse.bar_width};
    bool                       m_old_use_sel_num{g_use_sel_num};
    std::string                m_old_sel_chars{g_sel_page.chars};
    std::string                m_old_message{g_msg};
};

} // namespace test_support

#endif
