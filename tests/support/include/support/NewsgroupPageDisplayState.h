/* NewsgroupPageDisplayState.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TEST_SUPPORT_NEWSGROUP_PAGE_DISPLAY_STATE_H
#define TEST_SUPPORT_NEWSGROUP_PAGE_DISPLAY_STATE_H

#include <support/MockEnvironment.h>
#include <support/NewsgroupPageStateTest.h>

#include <trn/datasrc.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rcstuff.h>
#include <trn/rt-page.h>
#include <trn/rthread.h>
#include <trn/terminal.h>
#include <trn/trn.h>

#include <array>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

namespace test_support
{

extern const std::array<std::string_view, 8> DISPLAY_GROUP_NAMES;

class NewsgroupPageDisplayState : public NewsgroupPageStateTest
{
protected:
    void        SetUp() override;
    void        TearDown() override;
    void        prepare_display(bool rereading, char mode, bool exclusive = false);
    void        cache_descriptions(std::optional<std::string_view> alpha);
    std::string render_page();
    std::string expected_rows(char mode, std::initializer_list<int> indices) const;
    void        expect_group_state() const;

    std::array<NewsgroupData *, 8> m_entries{};
    DataSource                     m_source{};
    Newsrc                         m_newsrc{};

private:
    Multirc                            m_multirc{};
    trn::testing::MockEnvironment      m_env;
    std::array<NewsgroupData, 8>       m_before{};
    std::array<SelectionItem, MAX_SEL> m_old_items{};
    Multirc                           *m_old_multirc{g_multirc};
    NewsgroupData                     *m_old_group{g_newsgroup_ptr};
    bool                               m_old_in_group{g_in_ng};
    bool                               m_old_group_listing{g_sel.group_listing};
    bool                               m_old_erase_screen{g_erase_screen};
    bool                               m_old_erase_each_line{g_erase_each_line};
    std::string                        m_old_display_mode{g_sel_grp_display_mode};
    std::size_t                        m_old_display_index{g_sel_grp_display_mode_index};
    int                                m_old_last_line{g_sel_page.last_line};
    bool                               m_old_at_end{g_sel_page.at_end};
    Article                           *m_old_last_article{g_sel_page.last_art};
    Subject                           *m_old_last_subject{g_sel_page.last_subj};
    int                                m_old_term_column{g_term_col};
    int                                m_old_scrolled{g_term_scrolled};
    int                                m_old_fire{g_fire_is_out};
    std::string_view                   m_old_home{g_tc_HO};
    std::string_view                   m_old_clear{g_tc_CD};
    std::string_view                   m_old_return{g_tc_CR};
    std::string_view                   m_old_standout{g_tc_SO};
    std::string_view                   m_old_end_standout{g_tc_SE};
};

} // namespace test_support

#endif
