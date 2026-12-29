// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/ReadingNavigation.h>
//
#include <trn/Article.h>
#include <trn/ArticleLocation.h>

#include <gtest/gtest.h>

class ReadingNavigationTest : public testing::TestWithParam<bool>
{
protected:
    Article           m_recent_article{};
    Article           m_current_article{};
    Article           m_target_article{};
    ReadingNavigation m_nav{
        {ArticleNum{3}, &m_target_article}, {ArticleNum{2}, &m_current_article}, {ArticleNum{1}, &m_recent_article}};
};

TEST_P(ReadingNavigationTest, commitsTheTargetAndRetainsThePreviousLocation)
{
    m_nav.target.art = GetParam() ? nullptr : &m_target_article;
    const ArticleLocation current = m_nav.current;
    const ArticleLocation target = m_nav.target;

    m_nav.commit_current();

    EXPECT_EQ(target, m_nav.target);
    EXPECT_EQ(target, m_nav.current);
    EXPECT_EQ(current, m_nav.recent);
}

TEST_P(ReadingNavigationTest, restoresTheCurrentLocationWithoutChangingHistory)
{
    m_nav.current.art = GetParam() ? nullptr : &m_current_article;
    const ArticleLocation current = m_nav.current;
    const ArticleLocation recent = m_nav.recent;

    m_nav.restore_current();

    EXPECT_EQ(current, m_nav.target);
    EXPECT_EQ(current, m_nav.current);
    EXPECT_EQ(recent, m_nav.recent);
}

INSTANTIATE_TEST_SUITE_P(ArticleOrGroupEnd, ReadingNavigationTest, testing::Bool(),
                         [](const testing::TestParamInfo<bool> &info) { return info.param ? "GroupEnd" : "Article"; });
