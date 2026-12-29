// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/MimeContext.h>
//
#include <support/mock_env.h>

#include <config/common.h>
#include <trn/artio.h>
#include <trn/datasrc.h>
#include <trn/file-contents.h>
#include <trn/head.h>
#include <trn/mime.h>
#include <trn/terminal.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

using namespace testing;

namespace
{

struct MimeBoundaryTest : Test
{
protected:
    void SetUp() override
    {
        m_old_mime_section = g_mime.section;
        m_parent.m_boundary = "part-boundary";
        m_parent.m_boundary_len = static_cast<short>(m_parent.m_boundary->size());
        m_current.m_prev = &m_parent;
        g_mime.section = &m_current;
    }

    void TearDown() override
    {
        g_mime.section = m_old_mime_section;
    }

    int end_of_section(std::string_view line)
    {
        return g_mime.end_of_section(line);
    }

    MimeSection  m_parent{};
    MimeSection  m_current{};
    MimeSection *m_old_mime_section{};
};

} // namespace

class MimeBoundaryLineTest : public MimeBoundaryTest, public testing::WithParamInterface<const char *>
{
};

TEST_P(MimeBoundaryLineTest, detectsBoundaryLine)
{
    const std::string line = "--part-boundary" + std::string{GetParam()};

    EXPECT_EQ(1, end_of_section(line));
}

TEST_P(MimeBoundaryLineTest, detectsFinalBoundaryLine)
{
    const std::string line = "--part-boundary--" + std::string{GetParam()};

    EXPECT_EQ(2, end_of_section(line));
}

INSTANTIATE_TEST_SUITE_P(LineEndings, MimeBoundaryLineTest, testing::Values("\n", "\r\n", ""),
                         [](const testing::TestParamInfo<const char *> &info)
                         { return info.index == 0   ? "Lf"
                                  : info.index == 1 ? "Crlf"
                                                    : "EndOfString"; });

class MimeBoundaryNestedLineTest : public MimeBoundaryLineTest
{
protected:
    void SetUp() override;

private:
    MimeSection m_outer{};
};

void MimeBoundaryNestedLineTest::SetUp()
{
    MimeBoundaryLineTest::SetUp();
    m_outer.m_boundary = "part";
    m_outer.m_boundary_len = static_cast<short>(m_outer.m_boundary->size());
    m_parent.m_prev = &m_outer;
}

TEST_P(MimeBoundaryNestedLineTest, detectsOuterBoundaryBeforeInnerPartEnds)
{
    const std::string line = "--part" + std::string{GetParam()};

    EXPECT_EQ(1, end_of_section(line));
}

TEST_P(MimeBoundaryNestedLineTest, detectsOuterEndingBeforeInnerPartEnds)
{
    const std::string line = "--part--" + std::string{GetParam()};

    EXPECT_EQ(2, end_of_section(line));
}

INSTANTIATE_TEST_SUITE_P(LineEndings, MimeBoundaryNestedLineTest, testing::Values("\n", "\r\n", ""));

TEST_F(MimeBoundaryTest, rejectsBoundaryPrefix)
{
    EXPECT_EQ(0, end_of_section("--part-boundary-extra\n"));
}

TEST_F(MimeBoundaryTest, rejectsBodyLine)
{
    EXPECT_EQ(0, end_of_section("body\n"));
}

namespace
{

struct MimeSetStateTest : Test
{
protected:
    void SetUp() override
    {
        m_old_art_fp = g_art_input.fp;
        m_old_data_source = g_data_source;
        m_old_mime_section = g_mime.section;
        m_old_mime_state = g_mime.state;

        head_init();
        m_input = std::tmpfile();
        ASSERT_NE(nullptr, m_input);

        m_current.m_prev = &m_parent;
        g_art_input.fp = m_input;
        g_data_source = &m_data_source;
        g_mime.section = &m_current;
    }

    void TearDown() override
    {
        if (m_input != nullptr)
        {
            std::fclose(m_input);
        }
        m_current.mime_clear_struct();
        m_parent.mime_clear_struct();
        g_art_input.fp = m_old_art_fp;
        g_data_source = m_old_data_source;
        g_mime.section = m_old_mime_section;
        g_mime.state = m_old_mime_state;
        head_final();
    }

    void write_article_remainder(std::string_view text)
    {
        ASSERT_EQ(text.size(), std::fwrite(text.data(), sizeof(char), text.size(), m_input));
        std::rewind(m_input);
    }

    std::FILE   *m_old_art_fp{};
    DataSource  *m_old_data_source{};
    MimeSection *m_old_mime_section{};
    MimeState    m_old_mime_state{};
    std::FILE   *m_input{};
    DataSource   m_data_source{};
    MimeSection  m_parent{};
    MimeSection  m_current{};
};

} // namespace

TEST_F(MimeSetStateTest, suppressesSubHeaderLineBetweenParts)
{
    write_article_remainder("\n");
    g_mime.state = BETWEEN_MIME;

    std::string line{"Content-Type: text/html\n"};
    if (mime_set_state(std::string_view{line}))
    {
        line.clear();
    }

    EXPECT_TRUE(line.empty());
    EXPECT_EQ(HTML_TEXT_MIME, g_mime.section->m_type);
    EXPECT_EQ(HTML_TEXT_MIME, g_mime.state);
}

TEST_F(MimeSetStateTest, returnsSuppressionForSubHeaderLine)
{
    write_article_remainder("\n");
    g_mime.state = BETWEEN_MIME;

    EXPECT_TRUE(mime_set_state(std::string_view{"Content-Type: text/html\n"}));

    EXPECT_EQ(HTML_TEXT_MIME, g_mime.section->m_type);
    EXPECT_EQ(HTML_TEXT_MIME, g_mime.state);
}

TEST_F(MimeSetStateTest, movesToBetweenMimeOnPartBoundary)
{
    m_parent.m_boundary = "part-boundary";
    m_parent.m_boundary_len = static_cast<short>(m_parent.m_boundary->size());
    g_mime.state = SKIP_MIME;

    std::string line{"--part-boundary\n"};
    if (mime_set_state(std::string_view{line}))
    {
        line.clear();
    }

    EXPECT_EQ("--part-boundary\n", line);
    EXPECT_EQ(BETWEEN_MIME, g_mime.state);
}

TEST_F(MimeSetStateTest, returnsNoSuppressionForPartBoundary)
{
    m_parent.m_boundary = "part-boundary";
    m_parent.m_boundary_len = static_cast<short>(m_parent.m_boundary->size());
    g_mime.state = SKIP_MIME;

    EXPECT_FALSE(mime_set_state(std::string_view{"--part-boundary\n"}));

    EXPECT_EQ(BETWEEN_MIME, g_mime.state);
}

namespace
{

struct MimeSubHeaderTest : Test
{
protected:
    void SetUp() override
    {
        m_old_mime_section = g_mime.section;
        m_old_mime_state = g_mime.state;
        head_init();
        g_mime.section = &m_mime_section;
        m_input = std::tmpfile();
        ASSERT_NE(nullptr, m_input);
    }

    void TearDown() override
    {
        if (m_input != nullptr)
        {
            std::fclose(m_input);
        }
        m_mime_section.mime_clear_struct();
        g_mime.section = m_old_mime_section;
        g_mime.state = m_old_mime_state;
        head_final();
    }

    MimeSection  m_mime_section{};
    MimeSection *m_old_mime_section{};
    MimeState    m_old_mime_state{};
    std::FILE   *m_input{};
};

} // namespace

TEST_F(MimeSubHeaderTest, parsesFoldedHeaders)
{
    constexpr std::string_view header{"Content-Type: multipart/mixed;\n"
                                      " boundary=\"part-boundary\"\n"
                                      "Content-Transfer-Encoding: base64\n"
                                      "Content-Disposition: inline;\n"
                                      " filename=\"part.bin\"\n"
                                      "\n"};
    ASSERT_EQ(header.size(), std::fwrite(header.data(), sizeof(char), header.size(), m_input));
    std::rewind(m_input);

    mime_parse_sub_header(m_input, {});

    EXPECT_EQ(MULTIPART_MIME, m_mime_section.m_type);
    EXPECT_EQ(MENCODE_BASE64, m_mime_section.m_encoding);
    EXPECT_EQ(MSF_INLINE, m_mime_section.m_flags);
    ASSERT_TRUE(m_mime_section.m_type_name);
    EXPECT_EQ("multipart/mixed", *m_mime_section.m_type_name);
    ASSERT_TRUE(m_mime_section.m_boundary);
    EXPECT_EQ("part-boundary", *m_mime_section.m_boundary);
    ASSERT_TRUE(m_mime_section.m_filename);
    EXPECT_EQ("part.bin", *m_mime_section.m_filename);
}

TEST_F(MimeSubHeaderTest, parsesSuppliedFirstHeaderLine)
{
    constexpr std::string_view header{"Content-Transfer-Encoding: base64\n"
                                      "\n"};
    ASSERT_EQ(header.size(), std::fwrite(header.data(), sizeof(char), header.size(), m_input));
    std::rewind(m_input);

    mime_parse_sub_header(m_input, "Content-Type: text/html\n");

    EXPECT_EQ(HTML_TEXT_MIME, m_mime_section.m_type);
    EXPECT_EQ(MENCODE_BASE64, m_mime_section.m_encoding);
    ASSERT_TRUE(m_mime_section.m_type_name);
    EXPECT_EQ("text/html", *m_mime_section.m_type_name);
}

TEST_F(MimeSubHeaderTest, aCrlfBlankLineLeavesTheFirstPayloadLineUnread)
{
    constexpr std::string_view input = "Content-Type: application/octet-stream\r\n"
                                       "Content-Transfer-Encoding: base64\r\n\r\nQUJD\r\n";
    ASSERT_EQ(input.size(), std::fwrite(input.data(), 1, input.size(), m_input));
    std::rewind(m_input);

    mime_parse_sub_header(m_input, {});

    std::string payload(6, '\0');
    EXPECT_EQ(payload.size(), std::fread(payload.data(), 1, payload.size(), m_input));
    EXPECT_EQ("QUJD\r\n", payload);
}

TEST_F(MimeSubHeaderTest, parsesContentNameHeader)
{
    constexpr std::string_view header{"Content-Name: (legacy name) part.txt\n"
                                      "\n"};
    ASSERT_EQ(header.size(), std::fwrite(header.data(), sizeof(char), header.size(), m_input));
    std::rewind(m_input);

    mime_parse_sub_header(m_input, {});

    ASSERT_TRUE(m_mime_section.m_filename);
    EXPECT_EQ("part.txt", *m_mime_section.m_filename);
}

namespace
{

struct HtmlFilterTest : Test
{
protected:
    void SetUp() override
    {
        m_old_mime_section = g_mime.section;
        m_old_cols = g_tc_COLS;
        m_old_word_wrap_offset = g_word_wrap_offset;

        g_mime.section = &m_mime_section;
        g_tc_COLS = 200;
        g_word_wrap_offset = 0;
    }

    void TearDown() override
    {
        m_mime_section.mime_clear_struct();
        g_mime.section = m_old_mime_section;
        g_tc_COLS = m_old_cols;
        g_word_wrap_offset = m_old_word_wrap_offset;
    }

    std::string filter(std::string_view text)
    {
        return g_mime.filter(text);
    }

    std::string filter(std::string_view first, std::string_view second)
    {
        std::string output = g_mime.filter(first);
        return g_mime.filter(second, output);
    }

    MimeSection                    m_mime_section{};
    MimeSection                   *m_old_mime_section{};
    int                            m_old_cols{};
    int                            m_old_word_wrap_offset{};
};

} // namespace

TEST_F(HtmlFilterTest, rendersLowerRomanListMarkers)
{
    EXPECT_EQ("List:\n\n   i. one\n  ii. two\n iii. three", //
              filter("List:<ol type=i><li>one<li>two<li>three</ol>"));
}

TEST_F(HtmlFilterTest, rendersUpperRomanListMarkers)
{
    EXPECT_EQ("List:\n\n   I. one\n  II. two\n III. three", //
              filter("List:<ol type=I><li>one<li>two<li>three</ol>"));
}

TEST_F(HtmlFilterTest, rendersBlockquoteCiteIndent)
{
    EXPECT_EQ("Intro\n\n> quoted", filter("Intro<blockquote type=cite>quoted</blockquote>"));
}

TEST_F(HtmlFilterTest, rendersBlockquoteBorderStyleIndent)
{
    EXPECT_EQ("Intro\n\n> quoted", filter("Intro<blockquote style=\"border-left: solid\">quoted</blockquote>"));
}

TEST_F(HtmlFilterTest, rendersUnorderedListCircleMarker)
{
    EXPECT_EQ("List:\n\n  o one", filter("List:<ul type=circle><li>one</ul>"));
}

TEST_F(HtmlFilterTest, rendersUnorderedListSquareMarker)
{
    EXPECT_EQ("List:\n\n  + one", filter("List:<ul type=square><li>one</ul>"));
}

TEST_F(HtmlFilterTest, treatsEmptyBlockquoteAttributesAsAbsent)
{
    EXPECT_EQ("Intro\n\n    quoted", filter("Intro<blockquote type= style=>quoted</blockquote>"));
}

TEST_F(HtmlFilterTest, treatsEmptyOrderedListTypeAsAbsent)
{
    EXPECT_EQ("List:\n\n 1. one", filter("List:<ol type=><li>one</ol>"));
}

TEST_F(HtmlFilterTest, rendersDecimalListMarkersPastTwoDigits)
{
    EXPECT_EQ("List:\n\n 1. one\n 2. two\n 3. three\n 4. four\n 5. five\n 6. six\n 7. seven\n 8. eight\n"
              " 9. nine\n10. ten",
              filter("List:<ol><li>one<li>two<li>three<li>four<li>five<li>six<li>seven<li>eight<li>nine<li>ten</ol>"));
}

TEST_F(HtmlFilterTest, rendersImageMarker)
{
    EXPECT_EQ("Before [Image] after", filter("Before <img src=x>after"));
}

TEST_F(HtmlFilterTest, rendersHorizontalRule)
{
    EXPECT_EQ("Before\n--\nAfter", filter("Before<hr>After"));
}

TEST_F(HtmlFilterTest, preservesPreformattedWhitespace)
{
    EXPECT_EQ("Before\n\n  a\n b\n\nAfter", filter("Before<pre>  a\n b</pre>After"));
}

TEST_F(HtmlFilterTest, rendersNamedEntities)
{
    EXPECT_EQ("Tom & Jerry <tag>", filter("Tom &amp; Jerry &lt;tag&gt;"));
}

TEST_F(HtmlFilterTest, wrapsLongPlainTextAtWhitespace)
{
    g_tc_COLS = 30;

    EXPECT_EQ("alpha beta gamma delta epsilon\nzeta eta", //
              filter("alpha beta gamma delta epsilon zeta eta"));
}

TEST_F(HtmlFilterTest, keepsPartialTagNameAcrossCalls)
{
    EXPECT_EQ("List:\n\n 1. one", filter("List:<o", "l><li>one</ol>"));
}
