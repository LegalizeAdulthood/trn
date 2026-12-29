/* NewsgroupPageStateTest.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <support/NewsgroupPageStateTest.h>

#include <trn/only.h>
#include <trn/search.h>

namespace test_support
{

void NewsgroupPageStateTest::SetUp()
{
    m_groups.reserve(8);
    g_ng_order = {};
    g_sel_page.page_ngd = nullptr;
    g_sel_page.next_ngd = nullptr;
    g_newsgroup_count = NewsgroupNum{};
    g_newsgroup_min_to_read = TR_ONE;
    g_sel.mode = SM_NEWSGROUP;
    g_sel.sort = SS_NATURAL;
    g_sel.direction = 1;
    g_sel.exclusive = false;
    g_paranoid = false;
    g_verbose = false;
    g_tc_LINES = 24;
    g_tc_COLS = 80;
    g_mouse.bar_width = 0;
    g_use_sel_num = false;
    set_read_scope(false);
    search_init();
    g_only.push_only();
}

void NewsgroupPageStateTest::TearDown()
{
    pop_only();
    g_ng_order = std::move(m_old_order);
    g_sel_page.page_ngd = m_old_page;
    g_sel_page.next_ngd = m_old_next;
    g_newsgroup_count = m_old_count;
    g_newsgroup_min_to_read = m_old_minimum;
    g_selected_count = m_old_selected;
    g_obj_count = m_old_objects;
    g_sel.mode = m_old_mode;
    g_sel.sort = m_old_sort;
    g_sel.direction = m_old_direction;
    g_sel.mask = m_old_mask;
    g_sel.rereading = m_old_rereading;
    g_sel.exclusive = m_old_exclusive;
    g_paranoid = m_old_paranoid;
    g_verbose = m_old_verbose;
    g_sel_page.total_obj_cnt = m_old_total;
    g_sel_page.prior_obj_cnt = m_old_prior;
    g_sel_page.page_obj_cnt = m_old_page_objects;
    g_sel_page.page_item_cnt = m_old_page_items;
    g_sel_page.item_index = m_old_item_index;
    g_term_line = m_old_term_line;
    g_tc_LINES = m_old_lines;
    g_tc_COLS = m_old_columns;
    g_mouse.bar_width = m_old_mouse_width;
    g_use_sel_num = m_old_use_sel_num;
    g_sel_page.chars = m_old_sel_chars;
    g_msg = m_old_message;
}

void NewsgroupPageStateTest::set_read_scope(bool rereading)
{
    g_sel.rereading = rereading;
    g_sel.mask = rereading ? AGF_DEL_SEL : AGF_SEL;
}

NewsgroupData &NewsgroupPageStateTest::add_group(std::string_view name, ArticleUnread unread, NewsgroupFlags flags)
{
    EXPECT_LT(m_groups.size(), m_groups.capacity());
    NewsgroupData &group = m_groups.emplace_back();
    group.m_rc_line = std::string{name} + ": ";
    group.m_num_offset = static_cast<int>(name.size()) + 1;
    group.m_subscribe_char = ':';
    group.hide_subscribe_char();
    group.m_abs_first = ArticleNum{1};
    group.m_to_read = unread;
    group.m_flags = flags;
    g_ng_order.append(&group);
    ++g_newsgroup_count;
    return group;
}

void NewsgroupPageStateTest::initialize_page()
{
    init_pages(PRESERVE_PAGE);
    Selection no_search{};
    no_search.op = OI_NONE;
    (void) calc_page(no_search);
}

std::vector<std::string> NewsgroupPageStateTest::groups_with_flag(NewsgroupFlags flag) const
{
    std::vector<std::string> names;
    for (const NewsgroupData *group : g_ng_order.order)
    {
        if (group->m_flags & flag)
        {
            names.emplace_back(group->rc_name());
        }
    }
    return names;
}

} // namespace test_support
