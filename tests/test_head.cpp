// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/head.h>
//
#include <trn/art.h>
#include <trn/cache.h>
#include <trn/datasrc.h>

#include <gtest/gtest.h>

#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>

namespace
{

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
