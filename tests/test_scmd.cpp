// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/Article.h>
#include <trn/cache.h>
#include <trn/charsubst.h>
#include <trn/ngdata.h>
#include <trn/sadesc.h>
#include <trn/scan.h>
#include <trn/scanart.h>
#include <trn/scmd-internal.h>
#include <trn/scmd.h>
#include <trn/score.h>
#include <trn/smisc.h>
#include <trn/Subject.h>
#include <trn/terminal.h>

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace
{

class ScanCommandTest : public testing::Test
{
protected:
    void SetUp() override
    {
        g_cache.article_list.clear();
        g_subst.reset_mode();
        g_last_art = ArticleNum{1};
        g_art_scan.cur_type = S_ART;
        g_art_scan.status_cols = 3;
        m_old_s_ptr_page_line = g_art_scan.ptr_page_line;
        m_old_s_bot_ent = g_art_scan.bot_ent;
        m_old_s_ref_bot = g_art_scan.ref_bot;
        m_old_s_bot_lines = g_art_scan.bot_lines;
        m_old_tc_lines = g_tc_LINES;
        m_old_tc_bc = g_tc_BC;
        m_old_tc_ce = g_tc_CE;
        m_old_tc_cm = g_tc_CM;
        m_old_erase_char = g_erase_char;
        g_sa_ents.assign(2, ScanArticleEntryData{});

        g_sa_ents[1].artnum = ArticleNum{1};
        Article *article = g_cache.ptr(ArticleNum{1});
        article->m_from = m_author;
        article->m_flags = AF_EXISTS | AF_UNREAD;

        g_scoring.initialized = false;
        g_sa_mode_desc_art_num = false;
        g_sa_mode_desc_author = true;
        g_sa_mode_desc_score = false;
        g_sa_mode_desc_thread_count = false;
        g_sa_mode_desc_subject = false;
        g_sa_mode_desc_summary = false;
        g_sa_mode_desc_keyw = false;

        g_art_scan.ptr_page_line = 0;
        g_art_scan.bot_ent = 11;
        g_art_scan.ref_bot = false;
        g_art_scan.bot_lines = 1;
        g_tc_LINES = 24;
        g_tc_BC = "\b";
        g_tc_CE = "";
        g_tc_CM = "\033[%d;%dH";
        g_erase_char = '\b';
    }

    void TearDown() override
    {
        g_art_scan.ptr_page_line = m_old_s_ptr_page_line;
        g_art_scan.bot_ent = m_old_s_bot_ent;
        g_art_scan.ref_bot = m_old_s_ref_bot;
        g_art_scan.bot_lines = m_old_s_bot_lines;
        g_tc_LINES = m_old_tc_lines;
        g_tc_BC = m_old_tc_bc;
        g_tc_CE = m_old_tc_ce;
        g_tc_CM = m_old_tc_cm;
        g_erase_char = m_old_erase_char;
        g_cache.article_list.clear();
        g_sa_ents.clear();
        g_subst.set_mode('\0');
        g_last_art = ArticleNum{};
        g_art_scan.cur_type = S_NONE;
        g_art_scan.status_cols = 0;
    }

    std::string          m_author{"Casey Mixed <case@example.com>"};
    Subject              m_subject{};
    short                m_old_s_ptr_page_line{};
    long                 m_old_s_bot_ent{};
    bool                 m_old_s_ref_bot{};
    short                m_old_s_bot_lines{};
    int                  m_old_tc_lines{};
    std::string_view     m_old_tc_bc;
    std::string_view     m_old_tc_ce;
    std::string_view     m_old_tc_cm;
    char                 m_old_erase_char{};
};

using DescriptionMatchCase = std::pair<std::string_view, bool>;

class ScanDescriptionMatchTest : public ScanCommandTest, public testing::WithParamInterface<DescriptionMatchCase>
{
};

using ScanSearchMessageCase = std::tuple<char, bool, std::string_view>;

class ScanCommandSearchTest : public testing::TestWithParam<ScanSearchMessageCase>
{
};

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

TEST_P(ScanDescriptionMatchTest, matchesDescriptionIgnoringCase)
{
    const bool matches = scmd_match_description_for_test(1, GetParam().first);

    EXPECT_EQ(GetParam().second, matches);
}

INSTANTIATE_TEST_SUITE_P(SearchText, ScanDescriptionMatchTest,
                         testing::Values(DescriptionMatchCase{"mixed", true}, DescriptionMatchCase{"CASEY", true},
                                         DescriptionMatchCase{"missing", false}));

TEST_F(ScanCommandTest, jumpNumberReadsSecondDigit)
{
    g_pushback.push('2');

    testing::internal::CaptureStdout();
    scmd_jump_num_for_test('1');
    testing::internal::GetCapturedStdout();

    EXPECT_EQ(11, g_art_scan.ptr_page_line);
}

TEST_F(ScanCommandTest, jumpNumberPushesBackCommandAfterFirstDigit)
{
    g_pushback.push('x');

    testing::internal::CaptureStdout();
    scmd_jump_num_for_test('1');
    testing::internal::GetCapturedStdout();

    EXPECT_EQ(0, g_art_scan.ptr_page_line);
    const std::string command = get_cmd();
    ASSERT_FALSE(command.empty());
    EXPECT_EQ('x', command.front());
}

TEST_F(ScanCommandTest, finishCommandCompletesCommandText)
{
    push_string("topic\n", 0200);

    testing::internal::CaptureStdout();
    const std::string command = s_finish_cmd("", "/");
    testing::internal::GetCapturedStdout();

    EXPECT_EQ("/topic", command);
}

TEST_P(ScanCommandSearchTest, reportsNoMatchForTheSearchDirectionAndWrapState)
{
    const std::string message{scmd_search_error_message_for_test(std::get<0>(GetParam()), std::get<1>(GetParam()))};

    EXPECT_EQ(std::get<2>(GetParam()), message);
}

INSTANTIATE_TEST_SUITE_P(DirectionAndWrap, ScanCommandSearchTest,
                         testing::Values(ScanSearchMessageCase{'/', false, "No matches forward from current point."},
                                         ScanSearchMessageCase{'?', false, "No matches backward from current point."},
                                         ScanSearchMessageCase{'g', false, "No matches."},
                                         ScanSearchMessageCase{'g', true, "No other entry matches."}));

TEST_F(ScanCommandTest, subjectDescriptionShortensReplyPrefix)
{
    Article *article = g_cache.ptr(ArticleNum{1});
    article->m_subj = &m_subject;
    article->m_flags |= AF_HAS_RE;
    m_subject.m_str = "Re: Replied Subject";

    EXPECT_EQ("> Replied Subject", std::string{sa_desc_subject(1)});
}

TEST_F(ScanCommandTest, articleStatusShowsUnreadSelectedAndMarked)
{
    sa_select1(1);
    sa_mark(1);

    EXPECT_EQ("+*x", sa_get_stat_chars(1, 1));
}

TEST_F(ScanCommandTest, articleStatusShowsReadArticle)
{
    g_cache.ptr(ArticleNum{1})->m_flags = AF_EXISTS;

    EXPECT_EQ("-..", sa_get_stat_chars(1, 1));
}

TEST_F(ScanCommandTest, articleStatusUsesBlanksForUnknownStatusLine)
{
    EXPECT_EQ("   ", sa_get_stat_chars(1, 2));
}

TEST_F(ScanCommandTest, scanStatusHidesStatusWhenColumnWidthIsZero)
{
    g_art_scan.status_cols = 0;

    EXPECT_EQ("", s_get_statchars(1, 1));
}
