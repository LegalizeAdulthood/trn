/* test_BulkCommandStatus.cpp - unit tests for BulkCommandStatus
 * vi: set sw=4 ts=8 ai sm noet :
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/BulkCommandStatus.h>
//
#include <config/common.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/terminal.h>

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <string_view>

using namespace testing;

class PerformStatusEndTest : public Test
{
protected:
    void SetUp() override
    {
        m_old_msg = g_msg;
        m_old_perform_count = g_status.perform_count;
        m_old_error_occurred = g_error_occurred;
        m_old_subj_line = g_subj_line;
        m_old_page_line = g_page_line;
        m_old_performed_article_loop = g_status.performed_article_loop;
        m_old_selected_count = g_selected_count;
        m_old_missing_count = g_missing_count;
        m_old_sel_mode = g_sel.mode;
        m_old_spin_count = g_progress.count;
        m_old_tc_BC = g_tc_BC;
    }

    void TearDown() override
    {
        g_msg = m_old_msg;
        g_status.perform_count = m_old_perform_count;
        g_error_occurred = m_old_error_occurred;
        g_subj_line = m_old_subj_line;
        g_page_line = m_old_page_line;
        g_status.performed_article_loop = m_old_performed_article_loop;
        g_selected_count = m_old_selected_count;
        g_missing_count = m_old_missing_count;
        g_sel.mode = m_old_sel_mode;
        g_progress.count = m_old_spin_count;
        g_tc_BC = m_old_tc_BC;
    }

    void begin_status(int count, ArticleUnread selected_count = ArticleUnread{},
                      ArticleUnread missing_count = ArticleUnread{})
    {
        g_selected_count = selected_count;
        g_missing_count = missing_count;
        g_status.init(count);
    }

    std::string                m_old_msg;
    int                        m_old_perform_count{};
    bool                       m_old_error_occurred{};
    std::optional<std::string> m_old_subj_line;
    int                        m_old_page_line{};
    bool                       m_old_performed_article_loop{};
    ArticleUnread              m_old_selected_count{};
    ArticleUnread              m_old_missing_count{};
    SelectionMode              m_old_sel_mode{};
    int                        m_old_spin_count{};
    std::string_view           m_old_tc_BC;
};

TEST_F(PerformStatusEndTest, reportsNoArticlesAffected)
{
    begin_status(3);

    const int result = g_status.end(3, "article");

    EXPECT_EQ(0, result);
    EXPECT_EQ("No articles affected.", g_msg);
}

TEST_F(PerformStatusEndTest, reportsThreadMatchesWithoutArticleLoop)
{
    begin_status(0);
    g_status.performed_article_loop = false;
    g_sel.mode = SM_THREAD;
    g_status.perform_count = 1;

    const int result = g_status.end(0, "article");

    EXPECT_EQ(1, result);
    EXPECT_EQ("1 thread matched.", g_msg);
}

TEST_F(PerformStatusEndTest, reportsKilledArticles)
{
    begin_status(5);
    g_status.perform_count = 2;

    const int result = g_status.end(3, "article");

    EXPECT_EQ(2, result);
    EXPECT_EQ("2 articles killed.", g_msg);
}

TEST_F(PerformStatusEndTest, reportsDeselectedArticles)
{
    begin_status(3, ArticleUnread{3});
    g_selected_count = ArticleUnread{1};
    g_status.perform_count = -2;

    const int result = g_status.end(3, "article");

    EXPECT_EQ(1, result);
    EXPECT_EQ("2 articles deselected.", g_msg);
}

TEST_F(PerformStatusEndTest, reportsMissingArticlesWithPluralModifier)
{
    begin_status(5);
    g_missing_count = ArticleUnread{2};
    g_status.perform_count = 2;

    const int result = g_status.end(1, "article");

    EXPECT_EQ(2, result);
    EXPECT_EQ("2 articles killed(, 2  were missing).", g_msg);
}

TEST_F(PerformStatusEndTest, emitsSpinnerCharacters)
{
    begin_status(3);
    g_tc_BC = "\b";

    testing::internal::CaptureStdout();
    g_status.status(3, 1);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(">\b", output);
}
