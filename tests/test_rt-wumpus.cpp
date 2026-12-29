// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/rt-wumpus.h>
//
#include <support/UnderlineFixture.h>
#include <tests/test_config.h>

#include <trn/art.h>
#include <trn/Article.h>
#include <trn/artio.h>
#include <trn/artstate.h>
#include <trn/backpage.h>
#include <trn/charsubst.h>
#include <trn/final.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rt-select.h>
#include <trn/smisc.h>
#include <trn/Subject.h>
#include <trn/terminal.h>
#include <trn/ThreadTreeView.h>
#include <trn/trn.h>
#include <trn/univ.h>
#include <trn/utf.h>
#include <util/env.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <ostream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace
{

class TreeRenderingTest : public testing::Test
{
protected:
    void SetUp() override
    {
        m_old_tmp_dir = g_tmp_dir;
        m_old_curr_artp = g_nav.current.art;
        m_old_recent_artp = g_nav.recent.art;
        m_old_selected_only = g_sel.selected_only;
        m_old_do_hiding = g_do_hiding;
        m_old_char_subst = g_subst.current_mode();
        m_old_max_tree_lines = g_max_tree_lines;
        m_old_threaded_group = g_threaded_group;
        m_old_tc_cols = g_tc_COLS;
        m_old_tc_so = g_tc_SO;
        m_old_tc_se = g_tc_SE;
        m_old_tc_us = g_tc_US;
        m_old_tc_ue = g_tc_UE;
        m_old_tc_uc = g_tc_UC;
        m_old_tc_bc = g_tc_BC;
        m_old_fire_is_out = g_fire_is_out;
        m_old_erase_screen = g_erase_screen;

        const testing::TestInfo *test_info = testing::UnitTest::GetInstance()->current_test_info();
        m_output_dir = std::filesystem::path{TRN_TEST_TMP_DIR} / test_info->test_suite_name() / test_info->name();
        std::error_code error;
        std::filesystem::create_directories(m_output_dir, error);
        ASSERT_FALSE(error) << error.message();
        g_tmp_dir = m_output_dir.generic_string();
        g_back_page.init();

        m_subject.m_thread = &m_current;
        m_subject.m_thread_link = &m_subject;
        m_current.m_subj = &m_subject;
        m_current.m_child1 = &m_recent;
        m_current.m_flags = AF_EXISTS | AF_CACHED | AF_UNREAD;
        m_recent.m_subj = &m_subject;
        m_recent.m_parent = &m_current;
        m_recent.m_flags = AF_EXISTS | AF_CACHED | AF_UNREAD;

        g_nav.current.art = &m_current;
        g_nav.recent.art = &m_recent;
        g_sel.selected_only = false;
        g_do_hiding = false;
        g_subst.set_mode('\0');
        g_max_tree_lines = 6;
        g_tc_COLS = 40;
        g_tc_SO = m_standout_start;
        g_tc_SE = m_standout_end;
        g_tc_US = m_empty_capability;
        g_tc_UE = m_empty_capability;
        g_tc_UC = m_empty_capability;
        g_tc_BC = "\b";
        g_fire_is_out = 0;
        g_erase_screen = false;
    }

    void TearDown() override
    {
        g_back_page.final();
        g_tmp_dir = m_old_tmp_dir;
        std::error_code error;
        std::filesystem::remove_all(m_output_dir, error);
        EXPECT_FALSE(error) << error.message();

        g_nav.current.art = nullptr;
        g_tree_view.init();

        g_nav.current.art = m_old_curr_artp;
        g_nav.recent.art = m_old_recent_artp;
        g_sel.selected_only = m_old_selected_only;
        g_do_hiding = m_old_do_hiding;
        g_subst.set_mode(m_old_char_subst);
        g_max_tree_lines = m_old_max_tree_lines;
        g_threaded_group = m_old_threaded_group;
        g_tc_COLS = m_old_tc_cols;
        g_tc_SO = m_old_tc_so;
        g_tc_SE = m_old_tc_se;
        g_tc_US = m_old_tc_us;
        g_tc_UE = m_old_tc_ue;
        g_tc_UC = m_old_tc_uc;
        g_tc_BC = m_old_tc_bc;
        g_fire_is_out = m_old_fire_is_out;
        g_erase_screen = m_old_erase_screen;
    }

    char    m_empty_capability[1]{};
    char    m_standout_start[5]{"<so>"};
    char    m_standout_end[5]{"<se>"};
    Article m_current{};
    Article m_recent{};
    Subject m_subject{};

    std::filesystem::path m_output_dir;
    std::string           m_old_tmp_dir;

    Article    *m_old_curr_artp{};
    Article    *m_old_recent_artp{};
    bool        m_old_selected_only{};
    bool        m_old_do_hiding{};
    char        m_old_char_subst{};
    int         m_old_max_tree_lines{};
    bool        m_old_threaded_group{};
    int         m_old_tc_cols{};
    std::string_view m_old_tc_so;
    std::string_view m_old_tc_se;
    std::string_view m_old_tc_us;
    std::string_view m_old_tc_ue;
    std::string_view m_old_tc_uc;
    std::string_view m_old_tc_bc;
    int         m_old_fire_is_out{};
    bool        m_old_erase_screen{};
};

struct TreeFocusCase
{
    const char *name;
    std::size_t article;
    int         depth;
    int         line;
    int         first_depth;
    int         first_line;
};

void PrintTo(const TreeFocusCase &value, std::ostream *stream)
{
    *stream << value.name;
}

class ThreadTreeFocusTest : public TreeRenderingTest, public testing::WithParamInterface<TreeFocusCase>
{
protected:
    void SetUp() override;

    static constexpr std::size_t CHAIN_SIZE{9};

    std::array<Article, CHAIN_SIZE + 8> m_articles{};
    ThreadTreeView                      m_view;
};

void ThreadTreeFocusTest::SetUp()
{
    TreeRenderingTest::SetUp();
    m_subject.m_thread = &m_articles[0];
    for (Article &article : m_articles)
    {
        article.m_subj = &m_subject;
        article.m_flags = AF_EXISTS | AF_CACHED | AF_UNREAD;
    }
    for (std::size_t i = 1; i < CHAIN_SIZE; ++i)
    {
        m_articles[i - 1].m_child1 = &m_articles[i];
        m_articles[i].m_parent = &m_articles[i - 1];
    }
    m_articles[1].m_sibling = &m_articles[CHAIN_SIZE];
    for (std::size_t i = CHAIN_SIZE; i < m_articles.size(); ++i)
    {
        m_articles[i].m_parent = &m_articles[0];
        m_articles[i].m_sibling = i + 1 < m_articles.size() ? &m_articles[i + 1] : nullptr;
    }
    g_nav.current.art = &m_articles[GetParam().article];
    g_nav.recent.art = nullptr;
    g_max_tree_lines = 3;
}

class UnderPrintRenderingTest : public TreeRenderingTest
{
protected:
    void        SetUp() override;
    void        TearDown() override;
    std::string captured_output();

private:
    std::string m_old_input;
    std::string m_old_output;
    bool        m_capturing{};
};

void UnderPrintRenderingTest::SetUp()
{
    TreeRenderingTest::SetUp();
    m_old_input = input_charset_name();
    m_old_output = output_charset_name();
    utf_init("Latin1", "Latin1");
    g_tc_UC = "<uc>";
    testing::internal::CaptureStdout();
    m_capturing = true;
}

void UnderPrintRenderingTest::TearDown()
{
    if (m_capturing)
    {
        testing::internal::GetCapturedStdout();
    }
    utf_init(m_old_input, m_old_output);
    TreeRenderingTest::TearDown();
}

std::string UnderPrintRenderingTest::captured_output()
{
    m_capturing = false;
    return testing::internal::GetCapturedStdout();
}

struct UnderPrintScalarCase
{
    const char      *name;
    std::string_view input;
    std::string_view expected;
};

void PrintTo(const UnderPrintScalarCase &value, std::ostream *stream)
{
    *stream << value.name;
}

class UnderPrintScalarTest : public UnderPrintRenderingTest, public testing::WithParamInterface<UnderPrintScalarCase>
{
};

class UnderPrintControlTest : public UnderPrintRenderingTest, public testing::WithParamInterface<bool>
{
protected:
    void SetUp() override;

    std::string m_text;
    std::string m_expected;
};

void UnderPrintControlTest::SetUp()
{
    UnderPrintRenderingTest::SetUp();
    g_tc_US = "\x1B[4m";
    g_tc_UE = "\x1B[24m";
    g_tc_UC = GetParam() ? "<uc>" : "";
    m_text = "\x1B[4m";
    m_text += '\0';
    m_text += "\x7F\xC2\x9B";
    for (char ch : std::string_view{"^[[4m^@^?^["})
    {
        m_expected += ch;
        if (GetParam())
        {
            m_expected += "\b<uc>";
        }
    }
    if (!GetParam())
    {
        m_expected = "\x1B[4m" + m_expected + "\x1B[24m";
    }
}

class ThreadTreeArticleTest : public TreeRenderingTest
{
protected:
    void        SetUp() override;
    void        TearDown() override;
    std::string display_tree(std::string_view input = {});

    Article       m_branch{};
    Subject       m_branch_subject{};
    NewsgroupData m_group{};

private:
    ArticleLocation   m_old_target{g_nav.target};
    ArticleNum        m_old_curr_art{g_nav.current.num};
    ArticleNum        m_old_recent_art{g_nav.recent.num};
    ArticleNum        m_old_last_art{g_last_art};
    NewsgroupData    *m_old_newsgroup_ptr{g_newsgroup_ptr};
    DoNewsgroupResult m_old_exit_code{g_newsgroup_exit_code};
    ArticleUnread     m_old_selected_count{g_selected_count};
    int               m_old_selected_subj_cnt{g_selected_subj_cnt};
    bool              m_old_reread{g_reread};
    bool              m_old_force_last{g_force_last};
    bool              m_old_do_fseek{g_pager.do_fseek};
    bool              m_old_rotate{g_rotate};
    ArticlePosition   m_old_art_pos{g_art_input.pos};
    ArticleLine       m_old_art_line_num{g_art_input.line_num};
    ArticleLine       m_old_top_line{g_pager.top_line};
    GeneralMode       m_old_general_mode{g_general_mode};
    MinorMode         m_old_mode{g_mode};
    int               m_old_tc_lines{g_tc_LINES};
    int               m_old_page_line{g_page_line};
    int               m_old_term_line{g_term_line};
    int               m_old_term_col{g_term_col};
    char              m_old_int_count{g_int_count};
    bool              m_old_verbose{g_verbose};
    bool              m_old_in_ng{g_in_ng};
    bool              m_old_erase_each_line{g_erase_each_line};
    bool              m_old_allow_typeahead{g_allow_typeahead};
    bool              m_old_verify{g_verify};
    bool              m_old_s_default_cmd{g_s_default_cmd};
    bool              m_old_univ_default_cmd{g_univ_default_cmd};
    std::string_view  m_old_tc_cr{g_tc_CR};
    std::string_view  m_old_tc_ce{g_tc_CE};
    std::string_view  m_old_tc_cd{g_tc_CD};
    std::string       m_old_typeahead;
};

void ThreadTreeArticleTest::SetUp()
{
    TreeRenderingTest::SetUp();
    m_subject.m_str = "Re: Topic";
    m_subject.m_articles = &m_current;
    m_subject.m_thread_link = &m_branch_subject;
    m_subject.m_flags = SF_VISIT | SF_SEL;
    m_current.m_num = ArticleNum{1};
    m_current.m_flags |= AF_THREADED | AF_SEL;
    m_current.m_subj_next = &m_recent;
    m_recent.m_num = ArticleNum{2};
    m_recent.m_flags |= AF_THREADED;
    m_recent.m_sibling = &m_branch;
    m_branch.m_num = ArticleNum{3};
    m_branch.m_subj = &m_branch_subject;
    m_branch.m_parent = &m_current;
    m_branch.m_flags = AF_EXISTS | AF_CACHED | AF_THREADED | AF_UNREAD;
    m_branch_subject.m_str = "Re: Branch";
    m_branch_subject.m_articles = &m_branch;
    m_branch_subject.m_thread = &m_current;
    m_branch_subject.m_thread_link = &m_subject;
    m_branch_subject.m_flags = SF_VISIT;
    m_group.m_to_read = 3;
    g_newsgroup_ptr = &m_group;
    g_newsgroup_exit_code = NG_NORM;
    g_selected_count = 1;
    g_selected_subj_cnt = 1;
    g_nav.target.num = g_nav.recent.num = ArticleNum{2};
    g_nav.target.art = &m_recent;
    g_nav.current.num = ArticleNum{1};
    g_last_art = ArticleNum{3};
    g_threaded_group = true;
    g_reread = g_force_last = g_pager.do_fseek = g_rotate = false;
    g_art_input.pos = ArticlePosition{123};
    g_art_input.line_num = ArticleLine{41};
    g_pager.top_line = ArticleLine{15};
    g_general_mode = GM_READ;
    g_mode = MM_ARTICLE;
    g_tc_LINES = 24;
    g_page_line = 9;
    g_term_line = 12;
    g_term_col = 9;
    g_int_count = 0;
    g_verbose = false;
    g_in_ng = true;
    g_erase_each_line = false;
    g_allow_typeahead = true;
    g_verify = false;
    g_tc_CR = "<cr>";
    g_tc_CE = "<ce>";
    g_tc_CD = "<cd>";
    while (macro_pending())
    {
        m_old_typeahead += read_tty_char();
    }
}

void ThreadTreeArticleTest::TearDown()
{
    while (macro_pending())
    {
        (void) read_tty_char();
    }
    for (auto ch = m_old_typeahead.rbegin(); ch != m_old_typeahead.rend(); ++ch)
    {
        g_pushback.push(*ch);
    }
    g_nav.target = m_old_target;
    g_nav.current.num = m_old_curr_art;
    g_nav.recent.num = m_old_recent_art;
    g_last_art = m_old_last_art;
    g_newsgroup_ptr = m_old_newsgroup_ptr;
    g_newsgroup_exit_code = m_old_exit_code;
    g_selected_count = m_old_selected_count;
    g_selected_subj_cnt = m_old_selected_subj_cnt;
    g_reread = m_old_reread;
    g_force_last = m_old_force_last;
    g_pager.do_fseek = m_old_do_fseek;
    g_rotate = m_old_rotate;
    g_art_input.pos = m_old_art_pos;
    g_art_input.line_num = m_old_art_line_num;
    g_pager.top_line = m_old_top_line;
    g_general_mode = m_old_general_mode;
    g_mode = m_old_mode;
    g_tc_LINES = m_old_tc_lines;
    g_page_line = m_old_page_line;
    g_term_line = m_old_term_line;
    g_term_col = m_old_term_col;
    g_int_count = m_old_int_count;
    g_verbose = m_old_verbose;
    g_in_ng = m_old_in_ng;
    g_erase_each_line = m_old_erase_each_line;
    g_allow_typeahead = m_old_allow_typeahead;
    g_verify = m_old_verify;
    g_s_default_cmd = m_old_s_default_cmd;
    g_univ_default_cmd = m_old_univ_default_cmd;
    g_tc_CR = m_old_tc_cr;
    g_tc_CE = m_old_tc_ce;
    g_tc_CD = m_old_tc_cd;
    TreeRenderingTest::TearDown();
}

std::string ThreadTreeArticleTest::display_tree(std::string_view input)
{
    const ArticleLocation                  article = g_nav.target;
    const ArticleLocation                  current = g_nav.current;
    const ArticleLocation                  recent = g_nav.recent;
    const ArticleFlags                     current_flags = m_current.m_flags;
    const ArticleFlags                     recent_flags = m_recent.m_flags;
    const ArticleFlags                     branch_flags = m_branch.m_flags;
    const SubjectFlags                     subject_flags = m_subject.m_flags;
    const SubjectFlags                     branch_subject_flags = m_branch_subject.m_flags;
    const ArticleUnread                    unread = m_group.m_to_read;
    const ArticleUnread                    selected = g_selected_count;
    const bool                             selected_only = g_sel.selected_only;
    const MinorMode                        mode = g_mode;
    const char                             interrupts = g_int_count;
    g_pushback.push('q');
    for (auto ch = input.rbegin(); ch != input.rend(); ++ch)
    {
        g_pushback.push(*ch);
    }
    testing::internal::CaptureStdout();

    const ArticleSwitchResult result = art_switch("t");

    const std::string output = testing::internal::GetCapturedStdout();
    EXPECT_EQ(AS_ASK, result);
    EXPECT_EQ(article, g_nav.target);
    EXPECT_EQ(current, g_nav.current);
    EXPECT_EQ(recent, g_nav.recent);
    EXPECT_EQ(current_flags, m_current.m_flags);
    EXPECT_EQ(recent_flags, m_recent.m_flags);
    EXPECT_EQ(branch_flags, m_branch.m_flags);
    EXPECT_EQ(subject_flags, m_subject.m_flags);
    EXPECT_EQ(branch_subject_flags, m_branch_subject.m_flags);
    EXPECT_EQ(unread, m_group.m_to_read);
    EXPECT_EQ(selected, g_selected_count);
    EXPECT_EQ(1, g_selected_subj_cnt);
    EXPECT_EQ(selected_only, g_sel.selected_only);
    EXPECT_EQ(GM_READ, g_general_mode);
    EXPECT_EQ(mode, g_mode);
    EXPECT_EQ(NG_NORM, g_newsgroup_exit_code);
    EXPECT_EQ(ArticlePosition{123}, g_art_input.pos);
    EXPECT_EQ(ArticleLine{41}, g_art_input.line_num);
    EXPECT_EQ(ArticleLine{15}, g_pager.top_line);
    EXPECT_FALSE(g_reread);
    EXPECT_FALSE(g_force_last);
    EXPECT_FALSE(g_pager.do_fseek);
    EXPECT_FALSE(g_do_hiding);
    EXPECT_FALSE(g_rotate);
    EXPECT_TRUE(g_threaded_group);
    EXPECT_EQ(interrupts, g_int_count);
    EXPECT_TRUE(macro_pending());
    EXPECT_EQ('q', read_tty_char());
    EXPECT_FALSE(macro_pending());
    return output;
}

class ThreadTreeContextArticleTest : public ThreadTreeArticleTest, public testing::WithParamInterface<bool>
{
};

class ThreadTreeUnavailableArticleTest : public ThreadTreeArticleTest, public testing::WithParamInterface<bool>
{
};

constexpr char BRANCH_TREE[]{"\n[1] Topic\n[2] Branch\n\n  <so>[1]<se>+-[<so>1<se>]\n     \\-[2]\n\n"};

} // namespace

TEST_P(ThreadTreeFocusTest, keepsTheCurrentArticleInTheClippedHeaderTreeWindow)
{
    m_view.init();

    const TreeFocusCase &focus = GetParam();
    EXPECT_EQ(focus.depth, m_view.my_depth);
    EXPECT_EQ(focus.line, m_view.my_line);
    EXPECT_EQ(focus.first_depth, m_view.first_depth);
    EXPECT_EQ(focus.first_line, m_view.first_line);
    EXPECT_TRUE(std::any_of(m_view.lines.begin(), m_view.lines.end(),
                            [](const std::string &line) { return line.find('*') != std::string::npos; }));
    const int x = g_tc_COLS - 1 - m_view.max_depth + (focus.depth - m_view.first_depth) * 5;
    const int y = focus.line - m_view.first_line;
    EXPECT_EQ(&m_articles[focus.article], m_view.get_artp(x, y));
}

INSTANTIATE_TEST_SUITE_P(FocusPositions, ThreadTreeFocusTest,
                         testing::Values(TreeFocusCase{"Root", 0, 0, 0, 0, 0},
                                         TreeFocusCase{"EarlyReply", 2, 2, 0, 0, 0},
                                         TreeFocusCase{"DeepReply", 5, 5, 0, 2, 0},
                                         TreeFocusCase{"MiddleSibling", 11, 1, 3, 0, 2}),
                         [](const testing::TestParamInfo<TreeFocusCase> &info) { return info.param.name; });

TEST_F(TreeRenderingTest, currentAndRecentArticlesAreMarked)
{
    g_tree_view.init();

    testing::internal::CaptureStdout();
    const ArticleLine lines = tree_puts("+", ArticleLine{}, 0);
    const std::string output = testing::internal::GetCapturedStdout();

    std::string expected{"+"};
    expected.append(27, ' ');
    expected += "  <so>[1]<se>--[<so>1<se>]\n";
    EXPECT_EQ(expected, output);
    EXPECT_EQ(ArticleLine{1}, lines);
}

TEST_F(TreeRenderingTest, normalHeaderKeywordIsSplitFromValue)
{
    g_nav.current.art = nullptr;
    g_tree_view.init();

    testing::internal::CaptureStdout();
    const ArticleLine lines = tree_puts("From: Tester\nignored", ArticleLine{1}, 0);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("From: Tester\n", output);
    EXPECT_EQ(ArticleLine{1}, lines);
}

TEST_F(TreeRenderingTest, hiddenHeaderDecodesEncodedWords)
{
    g_nav.current.art = nullptr;
    g_do_hiding = true;
    g_tree_view.init();

    testing::internal::CaptureStdout();
    const ArticleLine lines = tree_puts("From: =?US-ASCII?B?Qm96byB0aGUgQ2xvd24=?=\nignored", ArticleLine{1}, 0);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("From: Bozo the Clown\n", output);
    EXPECT_EQ(ArticleLine{1}, lines);
}

TEST_F(TreeRenderingTest, hiddenHeaderSubstitutesDecodedLatinScalars)
{
    g_nav.current.art = nullptr;
    g_do_hiding = true;
    g_subst.set_mode('a');
    g_tree_view.init();
    const std::string raw{"From: =?ISO-8859-1?Q?=C4?=\xE2\x80\x99"};

    testing::internal::CaptureStdout();
    const ArticleLine lines = tree_puts(raw, ArticleLine{1}, 0);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("From: Ae\xE2\x80\x99\n", output);
    EXPECT_EQ(ArticleLine{1}, lines);
    EXPECT_EQ("From: =?ISO-8859-1?Q?=C4?=\xE2\x80\x99", raw);
}

TEST_F(TreeRenderingTest, unicodeModeSubstitutesDecodedHeaders)
{
    const std::string previous_charsets = g_subst.charsets;
    g_subst.charsets = "up";
    g_subst.reset_mode();
    g_nav.current.art = nullptr;
    g_do_hiding = true;
    g_tree_view.init();

    testing::internal::CaptureStdout();
    tree_puts("From: =?UTF-8?Q?=E2=80=99?=", ArticleLine{1}, 0);
    const std::string output = testing::internal::GetCapturedStdout();
    g_subst.charsets = previous_charsets;
    EXPECT_EQ("From: '\n", output);
}

TEST_F(TreeRenderingTest, texConversionDoesNotLeakBetweenHeaders)
{
    g_nav.current.art = nullptr;
    g_do_hiding = true;
    g_subst.set_mode('t');
    g_tree_view.init();

    testing::internal::CaptureStdout();
    tree_puts("From: =?US-ASCII?Q?=22A?=", ArticleLine{1}, 0);
    tree_puts("Other: \"", ArticleLine{2}, 0);
    tree_puts("From: A", ArticleLine{3}, 0);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("From: \xC3\x84\nOther: \"\nFrom: A\n", output);
}

TEST_F(TreeRenderingTest, headerWrapMeasuresUtf8Columns)
{
    g_nav.current.art = nullptr;
    g_do_hiding = true;
    g_tc_COLS = 10;
    g_tree_view.init();

    testing::internal::CaptureStdout();
    const ArticleLine lines = tree_puts("From: =?Latin1?Q?=C4=C4=C4?=", ArticleLine{1}, 0);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("From: \xC3\x84\xC3\x84\xC3\x84\n", output);
    EXPECT_EQ(ArticleLine{1}, lines);
}

TEST_F(TreeRenderingTest, headerHardWrapRetainsWholeUnicodeScalars)
{
    g_nav.current.art = nullptr;
    g_do_hiding = true;
    g_tc_COLS = 8;
    g_tree_view.init();

    testing::internal::CaptureStdout();
    const ArticleLine lines = tree_puts("From: =?Latin1?Q?=C4=C4?=", ArticleLine{1}, 0);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("From: \xC3\x84\n+     \xC3\x84\n", output);
    EXPECT_EQ(ArticleLine{2}, lines);
}

TEST_F(TreeRenderingTest, continuationLineUsesPreviousHeaderIndent)
{
    g_nav.current.art = nullptr;
    g_tree_view.init();

    testing::internal::CaptureStdout();
    const ArticleLine first_lines = tree_puts("From: Tester", ArticleLine{1}, 0);
    const ArticleLine second_lines = tree_puts(" continuation", ArticleLine{2}, 0);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("From: Tester\n+     continuation\n", output);
    EXPECT_EQ(ArticleLine{1}, first_lines);
    EXPECT_EQ(ArticleLine{1}, second_lines);
}

TEST_F(TreeRenderingTest, longHeaderValueWrapsAtWordBoundary)
{
    g_nav.current.art = nullptr;
    g_tc_COLS = 20;
    g_tree_view.init();

    testing::internal::CaptureStdout();
    const ArticleLine lines = tree_puts("From: alpha beta gamma delta", ArticleLine{1}, 0);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("From: alpha beta\n+     gamma delta\n", output);
    EXPECT_EQ(ArticleLine{2}, lines);
}

TEST_F(TreeRenderingTest, subjectLineGetsSubjectPrefixWhenUnthreaded)
{
    g_nav.current.art = nullptr;
    g_threaded_group = false;
    g_tree_view.init();

    testing::internal::CaptureStdout();
    const ArticleLine lines = tree_puts("Thread title", ArticleLine{1}, 1);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("Subject: Thread title\n", output);
    EXPECT_EQ(ArticleLine{1}, lines);
}

TEST_F(TreeRenderingTest, issue30SubjectRestoresUnderlineBeforeFollowingText)
{
    g_nav.current.art = nullptr;
    g_threaded_group = false;
    g_do_hiding = true;
    g_tc_COLS = 120;
    g_tc_US = "\x1B[4m";
    g_tc_UE = "\x1B[24m";
    g_fire_is_out = UNDERLINE | STANDOUT;
    g_tree_view.init();

    testing::internal::CaptureStdout();
    tree_puts(UNDERLINE_SUBJECT, ArticleLine{1}, 1);
    std::fputs("After\n", stdout);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("Subject: \x1B[4m" + std::string{UNDERLINE_DECODED_SUBJECT} + "\x1B[24m\nAfter\n", output);
}

TEST_F(TreeRenderingTest, issue30SubjectUnderlinesWholeScalarsOnUndercharTerminal)
{
    g_nav.current.art = nullptr;
    g_threaded_group = false;
    g_do_hiding = true;
    g_tc_COLS = 120;
    g_tc_UC = "<uc>";
    g_tree_view.init();
    std::string expected{"Subject: "};
    expected += "\xE2\x80\x9C\b<uc>";
    for (char ch : std::string_view{"Microsoft CEO says up to 30% of the company"})
    {
        expected += std::string{ch} + "\b<uc>";
    }
    expected += "\xE2\x80\x99\b<uc>";
    for (char ch : std::string_view{"s code was written by AI"})
    {
        expected += std::string{ch} + "\b<uc>";
    }
    expected += "\xE2\x80\x9D\b<uc>\nAfter\n";

    testing::internal::CaptureStdout();
    tree_puts(UNDERLINE_SUBJECT, ArticleLine{1}, 1);
    std::fputs("After\n", stdout);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(expected, output);
}

TEST_F(TreeRenderingTest, issue30WrappedSubjectRestoresUnderlineOnEveryLine)
{
    g_nav.current.art = nullptr;
    g_threaded_group = false;
    g_do_hiding = true;
    g_tc_COLS = 40;
    g_tc_US = "\x1B[4m";
    g_tc_UE = "\x1B[24m";
    g_fire_is_out = UNDERLINE | STANDOUT;
    g_tree_view.init();

    testing::internal::CaptureStdout();
    tree_puts(UNDERLINE_SUBJECT, ArticleLine{1}, 1);
    std::fputs("After\n", stdout);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("Subject: \x1B[4m\xE2\x80\x9CMicrosoft CEO says up to 30%\x1B[24m\n"
              "+        \x1B[4mof the company\xE2\x80\x99s code was\x1B[24m\n"
              "+        \x1B[4mwritten by AI\xE2\x80\x9D\x1B[24m\nAfter\n",
              output);
}

TEST_F(TreeRenderingTest, underPrintPreservesIssue30SubjectAndRestoresAttributes)
{
    g_tc_US = "\x1B[4m";
    g_tc_UE = "\x1B[24m";

    testing::internal::CaptureStdout();
    under_print(UNDERLINE_DECODED_SUBJECT);
    std::fputs("After", stdout);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("\x1B[4m" + std::string{UNDERLINE_DECODED_SUBJECT} + "\x1B[24mAfter", output);
}

TEST_P(UnderPrintScalarTest, underlinesWholeScalarsAndReplacesMalformedInput)
{
    under_print(GetParam().input);
    const std::string output = captured_output();

    EXPECT_EQ(GetParam().expected, output);
}

INSTANTIATE_TEST_SUITE_P(ScalarKinds, UnderPrintScalarTest,
                         testing::Values(UnderPrintScalarCase{"Wide", "\xE7\x95\x8C", "\xE7\x95\x8C\b\b<uc><uc>"},
                                         UnderPrintScalarCase{"Combining", "e\xCC\x81", "e\b<uc>\xCC\x81"},
                                         UnderPrintScalarCase{"Malformed", "\xFFZ", "\xEF\xBF\xBD\b<uc>Z\b<uc>"},
                                         UnderPrintScalarCase{
                                             "Mixed",
                                             "\xE7\x95\x8C"
                                             "e\xCC\x81\xFFZ",
                                             "\xE7\x95\x8C\b\b<uc><uc>e\b<uc>\xCC\x81\xEF\xBF\xBD\b<uc>Z\b<uc>"}));

TEST_P(UnderPrintControlTest, displaysControlsWithoutExecutingThem)
{
    under_print(m_text);
    const std::string output = captured_output();

    EXPECT_EQ(m_expected, output);
}

INSTANTIATE_TEST_SUITE_P(UnderlineCapabilities, UnderPrintControlTest, testing::Bool());

TEST_F(TreeRenderingTest, siblingBranchesAreRenderedOnSeparateLines)
{
    Article sibling{};
    sibling.m_subj = &m_subject;
    sibling.m_parent = &m_current;
    sibling.m_flags = AF_EXISTS | AF_CACHED | AF_UNREAD;
    m_recent.m_sibling = &sibling;

    g_tree_view.init();

    testing::internal::CaptureStdout();
    const ArticleLine lines = tree_puts("+", ArticleLine{}, 0);
    const ArticleLine second_lines = tree_puts("+", ArticleLine{1}, 0);
    const std::string output = testing::internal::GetCapturedStdout();

    std::string expected{"+"};
    expected.append(27, ' ');
    expected += "  <so>[1]<se>+-[<so>1<se>]\n";
    expected += "+";
    expected.append(27, ' ');
    expected += "     \\-[1]\n";
    EXPECT_EQ(expected, output);
    EXPECT_EQ(ArticleLine{1}, lines);
    EXPECT_EQ(ArticleLine{1}, second_lines);
}

TEST_P(ThreadTreeContextArticleTest, displaysTheLastReadArticleTreeWhilePreservingTheProspectiveArticle)
{
    if (GetParam())
    {
        g_nav.target.num = ArticleNum{4};
        g_nav.target.art = nullptr;
        g_mode = MM_ARTICLE_END;
    }

    const std::string output = display_tree();

    EXPECT_EQ(std::string{"<cr><ce><cr>"} + BRANCH_TREE, output);
    EXPECT_EQ(8, g_page_line);
    EXPECT_EQ(0, m_subject.m_misc);
    EXPECT_EQ(1, m_branch_subject.m_misc);
    EXPECT_EQ(19, g_term_line);
    EXPECT_EQ(0, g_term_col);
}

INSTANTIATE_TEST_SUITE_P(ProspectiveArticleOrGroupEnd, ThreadTreeContextArticleTest, testing::Bool());

TEST_F(ThreadTreeArticleTest, selectedOnlyModeDistinguishesUnselectedUnreadReplies)
{
    g_sel.selected_only = true;

    const std::string output = display_tree();

    EXPECT_EQ("<cr><ce><cr>\n[1] Topic\n[2] Branch\n\n  <so>[1]<se>+-<<so>1<se>>\n     \\-<2>\n\n", output);
}

TEST_F(ThreadTreeArticleTest, readRepliesUseParenthesesWhileRetainingTheirRecentArticleMarker)
{
    m_recent.m_flags &= ~AF_UNREAD;
    --m_group.m_to_read;

    const std::string output = display_tree();

    EXPECT_EQ("<cr><ce><cr>\n[1] Topic\n[2] Branch\n\n  <so>[1]<se>+-(<so>1<se>)\n     \\-[2]\n\n", output);
}

TEST_F(ThreadTreeArticleTest, aSingleArticleThreadDisplaysItsSubjectAndCurrentArticleMarker)
{
    m_current.m_child1 = nullptr;
    m_current.m_subj_next = nullptr;
    m_subject.m_thread_link = &m_subject;

    const std::string output = display_tree();

    EXPECT_EQ("<cr><ce><cr>\n[1] Topic\n\n  <so>[1]<se>\n\n", output);
    EXPECT_EQ(6, g_page_line);
}

TEST_P(ThreadTreeUnavailableArticleTest, aGroupWithNoLastReadArticleReportsThatNoTreeIsAvailable)
{
    g_nav.target.num = g_nav.current.num = ArticleNum{4};
    g_nav.target.art = g_nav.current.art = nullptr;
    g_mode = MM_ARTICLE_END;
    g_verbose = GetParam();

    const std::string output = display_tree();

    EXPECT_EQ(std::string{"<cr><ce><cr>"} + (GetParam() ? "\nNo article tree to display.\n" : "\nNo tree.\n"), output);
    EXPECT_EQ(1, g_page_line);
    EXPECT_EQ(14, g_term_line);
    EXPECT_EQ(0, g_term_col);
}

INSTANTIATE_TEST_SUITE_P(TerseOrVerbose, ThreadTreeUnavailableArticleTest, testing::Bool());

TEST_F(ThreadTreeArticleTest, screenAndLineErasureOptionsClearToTheEndOfTheScreenBeforeDisplayingTheTree)
{
    g_erase_screen = true;
    g_erase_each_line = true;

    const std::string output = display_tree();

    EXPECT_EQ(std::string{"<cr><cd><cr>"} + BRANCH_TREE, output);
}

TEST_F(ThreadTreeArticleTest, quittingTheMorePromptAfterTheSubjectLegendStopsBeforeTheTree)
{
    g_tc_LINES = 5;

    const std::string output = display_tree("q");

    EXPECT_NE(std::string::npos, output.find("\n[1] Topic\n[2] Branch\n\n"));
    EXPECT_NE(std::string::npos, output.find("<so>[MORE] <se>"));
    EXPECT_EQ(std::string::npos, output.find("+-["));
    EXPECT_EQ(-1, g_page_line);
}

TEST_F(ThreadTreeArticleTest, continuingTheMorePromptDisplaysTheCompleteTreeAndReturnsToReading)
{
    g_tc_LINES = 5;

    const std::string output = display_tree(" ");

    EXPECT_NE(std::string::npos, output.find("\n[1] Topic\n[2] Branch\n\n"));
    EXPECT_NE(std::string::npos, output.find("<so>[MORE] <se>"));
    EXPECT_NE(std::string::npos, output.find("  <so>[1]<se>+-[<so>1<se>]\n     \\-[2]\n\n"));
    EXPECT_EQ(4, g_page_line);
}

TEST_F(ThreadTreeArticleTest, aPendingInterruptStopsRenderingWithoutConsumingTheNextArticleCommand)
{
    g_int_count = 1;

    const std::string output = display_tree();

    EXPECT_EQ("<cr><ce><cr>", output);
    EXPECT_EQ(-1, g_page_line);
}

TEST_F(ThreadTreeArticleTest, aDeepReplyChainRetainsItsVisibleAncestorsWhenTheWidthLimitClipsDescendants)
{
    std::vector<Article> replies(18);
    m_subject.m_thread_link = &m_subject;
    m_current.m_child1 = &replies.front();
    for (std::size_t index = 0; index < replies.size(); ++index)
    {
        Article &reply = replies[index];
        reply.m_num = ArticleNum{static_cast<long>(index) + 2};
        reply.m_subj = &m_subject;
        reply.m_parent = index ? &replies[index - 1] : &m_current;
        reply.m_child1 = index + 1 < replies.size() ? &replies[index + 1] : nullptr;
        reply.m_flags = AF_EXISTS | AF_CACHED | AF_THREADED | AF_UNREAD;
    }
    g_nav.target.num = ArticleNum{1};
    g_nav.target.art = &m_current;
    g_nav.recent.num = ArticleNum{};
    g_nav.recent.art = nullptr;
    g_last_art = ArticleNum{19};
    m_group.m_to_read = 19;
    g_tc_COLS = 80;
    std::string expected{"<cr><ce><cr>\n[1] Topic\n\n  <so>[1]<se>"};
    for (int depth = 0; depth < 16; ++depth)
    {
        expected += "--[1]";
    }
    expected += "-\n\n";

    const std::string output = display_tree();

    EXPECT_EQ(expected, output);
}
