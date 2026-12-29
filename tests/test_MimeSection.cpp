// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/MimeSection.h>
//
#include <support/mock_env.h>

#include <config/common.h>
#include <trn/artio.h>
#include <trn/datasrc.h>
#include <trn/file-contents.h>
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

TEST(MimeParseParamsTest, returnsViewsWithoutModifyingInput)
{
    const std::string input{" (leading) multipart/mixed (type); "
                            "boundary = \"part\\\"-boundary\"; charset = utf-8"};

    const MimeParamViews parsed = mime_parse_params(input);

    EXPECT_EQ("multipart/mixed", parsed.value);
    EXPECT_THAT(parsed.params, ElementsAre("boundary = \"part\\\"-boundary\"", "charset = utf-8"));
}

TEST(MimeParseParamsTest, decodesEscapedQuotedValueWhenConsumed)
{
    const std::string input{"multipart/mixed; boundary = \"part\\\"-boundary\""};
    MimeSection       section{};

    section.mime_parse_type(input);

    ASSERT_TRUE(section.m_boundary);
    EXPECT_EQ("part\"-boundary", *section.m_boundary);
    section.mime_clear_struct();
}

TEST(MimeParseTypeTest, parsesMessagePartialParameters)
{
    MimeSection section{};

    section.mime_parse_type("message/partial; id=\"part-id\"; number=2; total=4");

    EXPECT_EQ(MESSAGE_MIME, section.m_type);
    ASSERT_TRUE(section.m_filename);
    EXPECT_EQ("part-id", *section.m_filename);
    EXPECT_EQ(2, section.m_part);
    EXPECT_EQ(4, section.m_total);
}

TEST(MimeParseTypeTest, preservesPrefixNumberParsing)
{
    MimeSection section{};

    section.mime_parse_type("message/partial; id=part-id; number=2x; total=4x");

    EXPECT_EQ(MESSAGE_MIME, section.m_type);
    EXPECT_EQ(2, section.m_part);
    EXPECT_EQ(4, section.m_total);
}

TEST(MimeDescriptionTest, describesTypeAndNormalizedFilename)
{
    MimeSection section{};
    section.m_type_name = "application/pdf";
    section.m_filename = "/tmp/report_pdf";

    const std::string description = section.mime_description();

    EXPECT_EQ("[Attachment type=application/pdf, name=report_pdf]\n", description);
}

namespace
{

using MimeEncodingCase = std::pair<std::string_view, MimeEncoding>;

class MimeParseEncodingTest : public TestWithParam<MimeEncodingCase>
{
protected:
    void SetUp() override
    {
        m_section.m_encoding = MENCODE_UNHANDLED;
    }

    MimeSection m_section{};
};

} // namespace

TEST_P(MimeParseEncodingTest, parsesOneEncodingValue)
{
    const MimeEncodingCase &input = GetParam();

    m_section.mime_parse_encoding(input.first);

    EXPECT_EQ(input.second, m_section.m_encoding);
}

INSTANTIATE_TEST_SUITE_P(NoEncoding, MimeParseEncodingTest,
                         Values(MimeEncodingCase{"", MENCODE_NONE}, MimeEncodingCase{" \t", MENCODE_NONE},
                                MimeEncodingCase{"7bit", MENCODE_NONE}, MimeEncodingCase{"8BIT", MENCODE_NONE},
                                MimeEncodingCase{"binary", MENCODE_NONE}));

INSTANTIATE_TEST_SUITE_P(TransferEncodings, MimeParseEncodingTest,
                         Values(MimeEncodingCase{"quoted-printable", MENCODE_QPRINT},
                                MimeEncodingCase{"base64", MENCODE_BASE64}, MimeEncodingCase{"x-uue", MENCODE_UUE},
                                MimeEncodingCase{"x-uuencode", MENCODE_UUE}));

INSTANTIATE_TEST_SUITE_P(TokenTerminators, MimeParseEncodingTest,
                         Values(MimeEncodingCase{"base64; charset=utf-8", MENCODE_BASE64},
                                MimeEncodingCase{"base64 (comment)", MENCODE_BASE64},
                                MimeEncodingCase{"base64 extra", MENCODE_BASE64}));

INSTANTIATE_TEST_SUITE_P(UnknownAndInvalidSuffixes, MimeParseEncodingTest,
                         Values(MimeEncodingCase{"rot13", MENCODE_UNHANDLED},
                                MimeEncodingCase{"base64x", MENCODE_UNHANDLED}));
