// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/ArticleScanSession.h>
//
#include <trn/sadisp-internal.h>
#include <trn/scan.h>
#include <trn/scanart.h>
#include <trn/scmd-internal.h>
#include <trn/score.h>
#include <trn/terminal.h>

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace
{

class ScanArticleDisplayTest : public testing::Test
{
protected:
    void SetUp() override
    {
        m_old_sa_mode_order = g_sa_mode_order;
        m_old_score_new_first = g_score_new_first;
    }

    void TearDown() override
    {
        g_sa_mode_order = m_old_sa_mode_order;
        g_score_new_first = m_old_score_new_first;
    }

    SaDisplayOrder m_old_sa_mode_order{};
    bool           m_old_score_new_first{};
};

} // namespace

TEST_F(ScanArticleDisplayTest, orderTextUsesArrivalOrder)
{
    g_sa_mode_order = SA_ORDER_ARRIVAL;

    EXPECT_EQ("arrival", std::string{sa_order_text_for_test()});
}

TEST_F(ScanArticleDisplayTest, orderTextUsesOldFirstScoreOrder)
{
    g_sa_mode_order = SA_ORDER_DESCENDING;
    g_score_new_first = false;

    EXPECT_EQ("score (old>new)", std::string{sa_order_text_for_test()});
}

TEST_F(ScanArticleDisplayTest, orderTextUsesNewFirstScoreOrder)
{
    g_sa_mode_order = SA_ORDER_DESCENDING;
    g_score_new_first = true;

    EXPECT_EQ("score (new>old)", std::string{sa_order_text_for_test()});
}

TEST_F(ScanArticleDisplayTest, orderTextUsesUnknownFallback)
{
    g_sa_mode_order = SA_ORDER_NONE;

    EXPECT_EQ("unknown", std::string{sa_order_text_for_test()});
}

namespace
{

struct ScanPageLookupCase
{
    const char       *name;
    ScanPageSearch    scope;
    long              ent;
    short             pointer;
    int               expected;
    long              bottom{4};
    std::vector<long> rows{101, 202, 303, 404, 505, 606};
};

class ScanPageLookupTest : public testing::TestWithParam<ScanPageLookupCase>
{
protected:
    void SetUp() override
    {
        const ScanPageLookupCase &test_case = GetParam();
        for (long ent : test_case.rows)
        {
            m_page.page_ents.push_back({ent, 1, 0, 0});
        }
        m_page.bot_ent = test_case.bottom;
        m_page.ptr_page_line = test_case.pointer;
    }

    ArticleScanSession m_page{};
};

} // namespace

TEST_P(ScanPageLookupTest, findsOnlyWithinTheRequestedVisiblePageRange)
{
    const ScanPageLookupCase &test_case = GetParam();

    const int page_line = m_page.find_on_page(test_case.ent, test_case.scope);

    EXPECT_EQ(test_case.expected, page_line);
}

INSTANTIATE_TEST_SUITE_P(
    ScopeAndPosition, ScanPageLookupTest,
    testing::Values(
        ScanPageLookupCase{"WholeBeforePointer", ScanPageSearch::WHOLE_PAGE, 101, 2, 0},
        ScanPageLookupCase{"WholeAtPointer", ScanPageSearch::WHOLE_PAGE, 303, 2, 2},
        ScanPageLookupCase{"WholeAtBottom", ScanPageSearch::WHOLE_PAGE, 505, 2, 4},
        ScanPageLookupCase{"WholeAbsent", ScanPageSearch::WHOLE_PAGE, 999, 2, -1},
        ScanPageLookupCase{"WholeHiddenRow", ScanPageSearch::WHOLE_PAGE, 606, 2, -1},
        ScanPageLookupCase{"AfterAdjacentRow", ScanPageSearch::AFTER_POINTER, 404, 2, 3},
        ScanPageLookupCase{"AfterAtBottom", ScanPageSearch::AFTER_POINTER, 505, 2, 4},
        ScanPageLookupCase{"AfterExcludesPointer", ScanPageSearch::AFTER_POINTER, 303, 2, -1},
        ScanPageLookupCase{"AfterExcludesEarlierRow", ScanPageSearch::AFTER_POINTER, 101, 2, -1},
        ScanPageLookupCase{"AfterDoesNotWrap", ScanPageSearch::AFTER_POINTER, 101, 4, -1},
        ScanPageLookupCase{"AfterHiddenRow", ScanPageSearch::AFTER_POINTER, 606, 2, -1},
        ScanPageLookupCase{"BeforeAdjacentRow", ScanPageSearch::BEFORE_POINTER, 202, 2, 1},
        ScanPageLookupCase{"BeforeAtTop", ScanPageSearch::BEFORE_POINTER, 101, 2, 0},
        ScanPageLookupCase{"BeforeExcludesPointer", ScanPageSearch::BEFORE_POINTER, 303, 2, -1},
        ScanPageLookupCase{"BeforeExcludesLaterRow", ScanPageSearch::BEFORE_POINTER, 505, 2, -1},
        ScanPageLookupCase{"BeforeDoesNotWrap", ScanPageSearch::BEFORE_POINTER, 505, 0, -1},
        ScanPageLookupCase{"WholeFirstMatch", ScanPageSearch::WHOLE_PAGE, 101, 2, 0, 4, {101, 202, 101, 202, 101, 606}},
        ScanPageLookupCase{
            "AfterFirstMatch", ScanPageSearch::AFTER_POINTER, 202, 0, 1, 4, {101, 202, 101, 202, 101, 606}},
        ScanPageLookupCase{
            "BeforeNearestMatch", ScanPageSearch::BEFORE_POINTER, 101, 4, 2, 4, {101, 202, 101, 202, 101, 606}},
        ScanPageLookupCase{"WholeEmptyPage", ScanPageSearch::WHOLE_PAGE, 101, 0, -1, -1, {}},
        ScanPageLookupCase{"AfterEmptyPage", ScanPageSearch::AFTER_POINTER, 101, 0, -1, -1, {}},
        ScanPageLookupCase{"BeforeEmptyPage", ScanPageSearch::BEFORE_POINTER, 101, 0, -1, -1, {}}),
    [](const testing::TestParamInfo<ScanPageLookupCase> &info) { return std::string{info.param.name}; });

namespace
{

class ScanOrderTest : public testing::Test
{
protected:
    void              SetUp() override;
    void              TearDown() override;
    std::vector<long> current_entries();

    int m_first_context{-1};
    int m_second_context{-1};
};

void ScanOrderTest::SetUp()
{
    m_first_context = g_art_scan.new_context(S_GROUP);
    g_art_scan.change_context(m_first_context);
    g_art_scan.order_add(3);
    g_art_scan.order_add(1);
    g_art_scan.order_add(2);
    g_art_scan.order_add(2);
}

void ScanOrderTest::TearDown()
{
    if (m_second_context >= 0)
    {
        g_art_scan.delete_context(m_second_context);
    }
    if (m_first_context >= 0)
    {
        g_art_scan.change_context(m_first_context);
        g_art_scan.delete_context(m_first_context);
    }
    g_art_scan.cur_type = S_NONE;
    g_art_scan.order_changed = false;
}

std::vector<long> ScanOrderTest::current_entries()
{
    std::vector<long> result;
    for (long entry = g_art_scan.first(); entry != 0; entry = g_art_scan.next(entry))
    {
        result.push_back(entry);
    }
    return result;
}

class SortedScanOrderTest : public ScanOrderTest
{
protected:
    void SetUp() override;
};

void SortedScanOrderTest::SetUp()
{
    ScanOrderTest::SetUp();
    g_art_scan.sort();
}

class ScanOrderEndpointTest : public SortedScanOrderTest, public testing::WithParamInterface<bool>
{
};

using ScanOrderStepCase = std::tuple<bool, long, long>;

class ScanOrderStepTest : public SortedScanOrderTest, public testing::WithParamInterface<ScanOrderStepCase>
{
};

class IndependentScanContextsTest : public SortedScanOrderTest
{
protected:
    void SetUp() override;
};

void IndependentScanContextsTest::SetUp()
{
    SortedScanOrderTest::SetUp();
    g_art_scan.save_context();
    m_second_context = g_art_scan.new_context(S_GROUP);
    g_art_scan.change_context(m_second_context);
    g_art_scan.order_add(20);
    g_art_scan.order_add(10);
    g_art_scan.sort();
    g_art_scan.save_context();
}

class RestoredScanContextTest : public IndependentScanContextsTest, public testing::WithParamInterface<bool>
{
protected:
    void SetUp() override;
};

void RestoredScanContextTest::SetUp()
{
    IndependentScanContextsTest::SetUp();
    if (GetParam())
    {
        g_art_scan.change_context(m_first_context);
    }
}

} // namespace

TEST_F(ScanOrderTest, sortsEntriesAndDiscardsDuplicates)
{
    g_art_scan.sort();

    EXPECT_EQ((std::vector<long>{1, 2, 3}), g_art_scan.contexts[m_first_context].ent_sort);
    EXPECT_EQ(2, g_art_scan.ent_sorted_max);
}

TEST_P(ScanOrderEndpointTest, returnsTheRequestedEndOfTheOrder)
{
    const long entry = GetParam() ? g_art_scan.last() : g_art_scan.first();

    EXPECT_EQ(GetParam() ? 3 : 1, entry);
}

INSTANTIATE_TEST_SUITE_P(FirstAndLast, ScanOrderEndpointTest, testing::Bool());

TEST_P(ScanOrderStepTest, stepsWithinTheOrderOrStopsAtItsBoundary)
{
    const long entry =
        std::get<0>(GetParam()) ? g_art_scan.prev(std::get<1>(GetParam())) : g_art_scan.next(std::get<1>(GetParam()));

    EXPECT_EQ(std::get<2>(GetParam()), entry);
}

INSTANTIATE_TEST_SUITE_P(DirectionAndPosition, ScanOrderStepTest,
                         testing::Values(ScanOrderStepCase{false, 1, 2}, ScanOrderStepCase{false, 2, 3},
                                         ScanOrderStepCase{false, 3, 0}, ScanOrderStepCase{true, 1, 0},
                                         ScanOrderStepCase{true, 3, 2}));

TEST_F(IndependentScanContextsTest, newContextUsesAnIndependentOrder)
{
    const std::vector<long> entries = current_entries();

    EXPECT_EQ((std::vector<long>{10, 20}), entries);
    EXPECT_EQ((std::vector<long>{1, 2, 3}), g_art_scan.contexts[m_first_context].ent_sort);
}

TEST_P(RestoredScanContextTest, restoresTheSavedOrderWhenReturningToAContext)
{
    g_art_scan.change_context(GetParam() ? m_second_context : m_first_context);
    const std::vector<long> entries = current_entries();

    EXPECT_EQ((GetParam() ? std::vector<long>{10, 20} : std::vector<long>{1, 2, 3}), entries);
    EXPECT_EQ(GetParam() ? 20 : 3, g_art_scan.last());
}

INSTANTIATE_TEST_SUITE_P(FirstAndSecond, RestoredScanContextTest, testing::Bool());
