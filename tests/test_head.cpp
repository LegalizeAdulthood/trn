// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/head.h>

#include <trn/art.h>
#include <trn/artio.h>
#include <trn/cache.h>
#include <trn/datasrc.h>
#include <trn/ngdata.h>
#include <trn/Subject.h>

#include <parsedate/parsedate.h>

#include <tests/test_config.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <system_error>

namespace
{

namespace fs = std::filesystem;

class HeaderLineTypeLookupTest : public testing::Test
{
protected:
    void SetUp() override;

    void TearDown() override
    {
        head_final();
    }
};

void HeaderLineTypeLookupTest::SetUp()
{
    head_init();
    g_parsed_header.head_buf.clear();
    g_header_rules.type[CUSTOM_LINE].name.clear();
    g_header_rules.type[CUSTOM_LINE].length = 0;
}

class HeaderNameCaseTest : public HeaderLineTypeLookupTest, public testing::WithParamInterface<const char *>
{
};

class HeaderParseTest : public testing::Test
{
protected:
    void SetUp() override
    {
        std::copy(std::begin(g_header_rules.type), std::end(g_header_rules.type), m_old_header_type.begin());
        m_old_header_positions = g_parsed_header.positions;
        m_old_article_list = std::move(g_cache.article_list);
        m_old_data_source = g_data_source;
        m_old_last_art = g_last_art;
        m_old_parsed_art = g_parsed_header.parsed_art;
        m_old_threaded_group = g_threaded_group;
        m_old_art_fp = g_art_input.fp;
        m_old_open_art = g_art_input.open_art;
        m_old_raw_art_size = g_raw_art_size;
        m_old_art_size = g_art_size;
        m_old_current_path = fs::current_path();

        const testing::TestInfo *test_info = testing::UnitTest::GetInstance()->current_test_info();
        m_output_dir = fs::path{TRN_TEST_TMP_DIR} / test_info->test_suite_name() / test_info->name();
        std::error_code error;
        fs::remove_all(m_output_dir, error);
        fs::create_directories(m_output_dir, error);
        fs::current_path(m_output_dir, error);

        head_init();
        g_art_input.fp = nullptr;
        g_art_buf.init();
        g_cache.article_list.clear();
        g_data_source = &m_data_source;
        g_last_art = TEST_ARTICLE;
        g_parsed_header.parsed_art = ArticleNum{};
        g_threaded_group = false;

        Article *article = g_cache.ptr(TEST_ARTICLE);
        article->m_flags = AF_EXISTS;
    }

    void TearDown() override
    {
        if (g_art_input.fp != nullptr)
        {
            std::fclose(g_art_input.fp);
            g_art_input.fp = nullptr;
        }
        g_art_buf.final();
        head_final();

        g_cache.article_list.clear();
        g_cache.article_list = std::move(m_old_article_list);
        std::copy(m_old_header_type.begin(), m_old_header_type.end(), std::begin(g_header_rules.type));
        g_parsed_header.positions = m_old_header_positions;
        g_data_source = m_old_data_source;
        g_last_art = m_old_last_art;
        g_parsed_header.parsed_art = m_old_parsed_art;
        g_threaded_group = m_old_threaded_group;
        g_art_input.fp = m_old_art_fp;
        g_art_input.open_art = m_old_open_art;
        g_raw_art_size = m_old_raw_art_size;
        g_art_size = m_old_art_size;

        std::error_code error;
        fs::current_path(m_old_current_path, error);
        fs::remove_all(m_output_dir, error);
    }

    void write_article(const std::string &text)
    {
        std::ofstream output{"1"};
        output << text;
        output.close();
        g_raw_art_size = ArticlePosition{static_cast<long>(text.size())};
        g_art_size = g_raw_art_size;
    }

    static constexpr ArticleNum TEST_ARTICLE{1};

    DataSource                        m_data_source{};
    Subject                           m_subject{};
    std::map<ArticleNum, Article>     m_old_article_list;
    std::array<HeaderType, HEAD_LAST> m_old_header_type;
    std::array<HeaderPosition, HEAD_LAST> m_old_header_positions;
    DataSource                       *m_old_data_source{};
    ArticleNum                        m_old_last_art{};
    ArticleNum                        m_old_parsed_art{};
    bool                              m_old_threaded_group{};
    std::FILE                        *m_old_art_fp{};
    ArticleNum                        m_old_open_art{};
    ArticlePosition                   m_old_raw_art_size{};
    ArticlePosition                   m_old_art_size{};
    fs::path                          m_old_current_path;
    fs::path                          m_output_dir;
};

class FoldedHeaderParseTest : public HeaderParseTest
{
protected:
    void SetUp() override;

    static constexpr const char *DATE = "Fri, 21 Nov 1997 09:55:06 -0600";
};

void FoldedHeaderParseTest::SetUp()
{
    HeaderParseTest::SetUp();
    m_subject.m_str = "Re: first continuation";
    g_cache.ptr(TEST_ARTICLE)->m_flags |= AF_CACHED;
    g_cache.ptr(TEST_ARTICLE)->m_subj = &m_subject;
    write_article(std::string{"From: writer@example.test\n"
                              "Subject: first\n"
                              " continuation\n"
                              "Date: "} +
                  DATE + "\n\nbody\n");
}

} // namespace

TEST_P(HeaderNameCaseTest, findsKnownHeaderIgnoringCase)
{
    const int line_type = g_header_rules.set_line_type(GetParam());

    EXPECT_EQ(SUBJ_LINE, line_type);
}

INSTANTIATE_TEST_SUITE_P(MixedAndUpperCase, HeaderNameCaseTest, testing::Values("Subject", "SUBJECT"));

TEST_F(HeaderLineTypeLookupTest, rejectsHeaderWithWhitespaceBeforeColon)
{
    EXPECT_EQ(SOME_LINE, g_header_rules.set_line_type("Subject "));
}

TEST_F(HeaderLineTypeLookupTest, recordsCustomHeaderNameInLowerCase)
{
    EXPECT_EQ(CUSTOM_LINE, get_header_num("X-Strange-Thing"));
    EXPECT_EQ("x-strange-thing", g_header_rules.type[CUSTOM_LINE].name);
}

TEST_F(HeaderLineTypeLookupTest, recordsCustomHeaderOffsetsIncludingContinuation)
{
    g_parsed_header.head_buf = "From: writer@example.test\n"
                 "X-Strange-Thing: first\n"
                 " continuation\n"
                 "Subject: later\n";
    const std::string            original_header = g_parsed_header.head_buf;
    const std::string::size_type custom_start = g_parsed_header.head_buf.find("X-Strange-Thing:");
    const std::string::size_type custom_end = g_parsed_header.head_buf.find("Subject:");
    ASSERT_NE(std::string::npos, custom_start);
    ASSERT_NE(std::string::npos, custom_end);

    EXPECT_EQ(CUSTOM_LINE, get_header_num("X-Strange-Thing"));

    EXPECT_EQ(ArticlePosition{static_cast<long>(custom_start)}, g_parsed_header.positions[CUSTOM_LINE].min_pos);
    EXPECT_EQ(ArticlePosition{static_cast<long>(custom_end)}, g_parsed_header.positions[CUSTOM_LINE].max_pos);
    EXPECT_EQ(original_header, g_parsed_header.head_buf);
}

TEST_F(HeaderParseTest, preservesHeaderOffsetsAcrossBufferGrowth)
{
    const std::string subject(LINE_BUF_LEN * 9, 'x');
    const std::string article = "From: writer@example.test\nSubject: " + subject + "\nX-Test: value\n\nbody\n";
    m_subject.m_str = "Re: " + subject;
    g_cache.ptr(TEST_ARTICLE)->m_flags |= AF_CACHED;
    g_cache.ptr(TEST_ARTICLE)->m_subj = &m_subject;
    write_article(article);

    ASSERT_TRUE(parse_header(TEST_ARTICLE));

    EXPECT_EQ(TEST_ARTICLE, g_parsed_header.parsed_art);
    EXPECT_EQ('F', g_parsed_header.head_buf.front());
    EXPECT_EQ("writer@example.test", fetch_lines(TEST_ARTICLE, FROM_LINE));
    EXPECT_EQ(subject, fetch_lines(TEST_ARTICLE, SUBJ_LINE));
}

TEST_F(FoldedHeaderParseTest, parsesFoldedSubject)
{
    ASSERT_TRUE(parse_header(TEST_ARTICLE));

    EXPECT_EQ("first\n continuation", fetch_lines(TEST_ARTICLE, SUBJ_LINE));
}

TEST_F(FoldedHeaderParseTest, interpretsDateHeader)
{
    ASSERT_TRUE(parse_header(TEST_ARTICLE));

    EXPECT_EQ(parsedate(DATE), g_cache.ptr(TEST_ARTICLE)->m_date);
}
