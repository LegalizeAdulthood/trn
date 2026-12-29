// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/MimeCapRegistry.h>
//
#include <support/mock_env.h>
#include <tests/test_config.h>
#include <tests/test_mime.h>

#include <config/common.h>
#include <trn/artio.h>
#include <trn/datasrc.h>
#include <trn/file-contents.h>
#include <trn/head.h>
#include <trn/mime.h>
#include <trn/terminal.h>
#include <trn/util.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

using namespace testing;

namespace
{

namespace fs = std::filesystem;

struct MimeTest : Test
{
    ~MimeTest() override = default;

protected:
    void SetUp() override;
    void TearDown() override
    {
        g_mimecap.final();
    }

    trn::testing::MockEnvironment                                               m_env;
    StrictMock<MockFunction<int(std::string_view shell, std::string_view cmd)>> m_exec;
};

void MimeTest::SetUp()
{
    m_env.expect_env("MIMECAPS", TRN_TEST_MIMECAP_FILE);
    g_mimecap.init();
    g_mimecap.set_executor(m_exec.AsStdFunction());
}

} // namespace

TEST_F(MimeTest, imageGif)
{
    MimeCapEntry *cap = g_mimecap.find(TRN_TEST_MIME_IMAGE_GIF_CONTENT_TYPE, MCF_NONE);

    ASSERT_NE(nullptr, cap);
    ASSERT_EQ(TRN_TEST_MIME_IMAGE_GIF_CONTENT_TYPE, cap->content_type);
    ASSERT_EQ(TRN_TEST_MIME_IMAGE_GIF_COMMAND, cap->command);
    ASSERT_TRUE(cap->test_command.empty());
    ASSERT_EQ(TRN_TEST_MIME_IMAGE_GIF_DESCRIPTION, cap->description);
    ASSERT_EQ(MCF_NONE, cap->flags);
}

TEST_F(MimeTest, escapedPercentBecomesInterpolatorLiteralPercent)
{
    MimeCapEntry *cap = g_mimecap.find("application/x-percent", MCF_NONE);

    ASSERT_NE(nullptr, cap);
    ASSERT_EQ("percent %%s", cap->command);
    ASSERT_TRUE(cap->test_command.empty());
    ASSERT_EQ("Escaped percent", cap->description);
    ASSERT_EQ(MCF_NONE, cap->flags);
}

TEST_F(MimeTest, preservesAQuotedTestExecutableAndItsArguments)
{
    constexpr std::string_view command = "\"/mailcap probe/viewer\" --probe";
    EXPECT_CALL(m_exec, Call(_, StrEq(command))).WillOnce(Return(0));

    MimeCapEntry *cap = g_mimecap.find("application/x-quoted-probe", MCF_NONE);

    ASSERT_NE(nullptr, cap);
    EXPECT_EQ(command, cap->test_command);
}

TEST_F(MimeTest, imageWildcardWithLabel)
{
    MimeCapEntry *cap = g_mimecap.find(TRN_TEST_MIME_IMAGE_ANY_CONTENT_TYPE, MCF_NONE);

    ASSERT_NE(nullptr, cap);
    ASSERT_EQ(TRN_TEST_MIME_IMAGE_ANY_CONTENT_TYPE, cap->content_type);
    ASSERT_EQ(TRN_TEST_MIME_IMAGE_ANY_COMMAND, cap->command);
    ASSERT_TRUE(cap->test_command.empty());
    ASSERT_EQ(TRN_TEST_MIME_IMAGE_ANY_DESCRIPTION, cap->description);
    ASSERT_EQ(MCF_NONE, cap->flags);
}

TEST_F(MimeTest, appleFileIgnoredParams)
{
    MimeCapEntry *cap = g_mimecap.find(TRN_TEST_MIME_APPLEFILE_CONTENT_TYPE, MCF_NONE);

    ASSERT_NE(nullptr, cap);
    ASSERT_EQ(TRN_TEST_MIME_APPLEFILE_CONTENT_TYPE, cap->content_type);
    ASSERT_EQ(TRN_TEST_MIME_APPLEFILE_COMMAND, cap->command);
    ASSERT_TRUE(cap->test_command.empty());
    ASSERT_EQ(TRN_TEST_MIME_APPLEFILE_DESCRIPTION, cap->description);
    ASSERT_EQ(MCF_NONE, cap->flags);
}

TEST_F(MimeTest, textPlainHasFlags)
{
    MimeCapEntry *cap = g_mimecap.find(TRN_TEST_MIME_TEXT_PLAIN_CONTENT_TYPE, MCF_NONE);

    ASSERT_NE(nullptr, cap);
    ASSERT_EQ(TRN_TEST_MIME_TEXT_PLAIN_CONTENT_TYPE, cap->content_type);
    ASSERT_EQ(TRN_TEST_MIME_TEXT_PLAIN_COMMAND, cap->command);
    ASSERT_TRUE(cap->test_command.empty());
    ASSERT_EQ(TRN_TEST_MIME_TEXT_PLAIN_DESCRIPTION, cap->description);
    ASSERT_EQ(MCF_NEEDS_TERMINAL | MCF_COPIOUS_OUTPUT, cap->flags);
}

namespace
{

struct MimeExecTest : MimeTest
{
protected:
    void SetUp() override
    {
        MimeTest::SetUp();
        g_decode_filename = TRN_TEST_MIME_PDF_DECODE_FILE;
        m_mime_section.mime_parse_type(TRN_TEST_MIME_PDF_CONTENT_TYPE "; " TRN_TEST_MIME_PDF_SECTION_PARAMS);
        g_mime.section = &m_mime_section;
    }
    void TearDown() override
    {
        g_mime.section = nullptr;
        g_decode_filename.clear();
        MimeTest::TearDown();
    }

    MimeSection m_mime_section{};
};

} // namespace

TEST_F(MimeExecTest, applicationPdfSuccessfulTestCommand)
{
    EXPECT_CALL(m_exec, Call(_, StrEq(TRN_TEST_MIME_PDF_TEST_EXEC_COMMAND))).WillOnce(Return(0));

    MimeCapEntry *cap = g_mimecap.find(TRN_TEST_MIME_PDF_CONTENT_TYPE, MCF_NONE);

    ASSERT_NE(nullptr, cap);
    ASSERT_EQ(TRN_TEST_MIME_PDF_CONTENT_TYPE, cap->content_type);
    ASSERT_EQ(TRN_TEST_MIME_PDF_COMMAND, cap->command);
    ASSERT_EQ(TRN_TEST_MIME_PDF_TEST_COMMAND, cap->test_command);
    ASSERT_EQ(TRN_TEST_MIME_PDF_DESCRIPTION, cap->description);
    ASSERT_EQ(MCF_NONE, cap->flags);
}

TEST_F(MimeExecTest, applicationPdfFailedTestCommand)
{
    EXPECT_CALL(m_exec, Call(_, _)).WillOnce(Return(1));

    MimeCapEntry *cap = g_mimecap.find(TRN_TEST_MIME_PDF_CONTENT_TYPE, MCF_NONE);

    ASSERT_EQ(nullptr, cap);
}

TEST_F(MimeExecTest, rejectsUnsupportedNameEscape)
{
    EXPECT_CALL(m_exec, Call(_, _)).Times(0);

    EXPECT_EQ(-1, g_mimecap.exec("viewer %n"));
}

TEST_F(MimeExecTest, rejectsUnsupportedFileEscape)
{
    EXPECT_CALL(m_exec, Call(_, _)).Times(0);

    EXPECT_EQ(-1, g_mimecap.exec("viewer %F"));
}

TEST_F(MimeExecTest, rejectsUnterminatedParameterEscape)
{
    EXPECT_CALL(m_exec, Call(_, _)).Times(0);

    EXPECT_EQ(-1, g_mimecap.exec("viewer %{name"));
}

namespace
{

struct CatDecodeTest : MimeTest
{
protected:
    void SetUp() override
    {
        MimeTest::SetUp();
        m_old_current_path = fs::current_path();
        m_old_art_fp = g_art_input.fp;
        m_old_mime_section = g_mime.section;
        m_old_data_source = g_data_source;
        m_old_no_wait_fork = g_no_wait_fork;
        m_old_decode_filename = g_decode_filename;

        const TestInfo *test_info = UnitTest::GetInstance()->current_test_info();
        m_output_dir = fs::path{TRN_TEST_TMP_DIR} / test_info->test_suite_name() / test_info->name();
        std::error_code error;
        fs::remove_all(m_output_dir, error);
        ASSERT_FALSE(error) << error.message();
        fs::create_directories(m_output_dir, error);
        ASSERT_FALSE(error) << error.message();
        fs::current_path(m_output_dir, error);
        ASSERT_FALSE(error) << error.message();

        m_input = std::tmpfile();
        ASSERT_NE(nullptr, m_input);

        g_mime.section = &m_mime_section;
        g_data_source = &m_data_source;
        g_art_input.fp = nullptr;
        g_no_wait_fork = true;
        m_mime_section.m_filename = "cat-output.txt";
    }

    void TearDown() override
    {
        if (g_art_input.fp == m_input)
        {
            g_art_input.fp = nullptr;
        }
        if (m_input != nullptr)
        {
            std::fclose(m_input);
        }
        std::error_code error;
        fs::current_path(m_old_current_path, error);
        g_art_input.fp = m_old_art_fp;
        g_mime.section = m_old_mime_section;
        g_data_source = m_old_data_source;
        g_no_wait_fork = m_old_no_wait_fork;
        g_decode_filename = m_old_decode_filename;
        MimeTest::TearDown();
    }

    void write_input(std::string_view text)
    {
        ASSERT_EQ(text.size(), std::fwrite(text.data(), sizeof(char), text.size(), m_input));
        std::rewind(m_input);
    }

    fs::path     m_old_current_path;
    fs::path     m_output_dir;
    std::FILE   *m_old_art_fp{};
    MimeSection *m_old_mime_section{};
    DataSource  *m_old_data_source{};
    bool         m_old_no_wait_fork{};
    std::string  m_old_decode_filename;
    DataSource   m_data_source{};
    MimeSection  m_mime_section{};
    std::FILE   *m_input{};
};

} // namespace

TEST_F(CatDecodeTest, copiesFileInputToDecodedFile)
{
    write_input("first line\nsecond line\n");

    testing::internal::CaptureStdout();
    EXPECT_EQ(DECODE_MAYBE_DONE, cat_decode(m_input, DECODE_START));
    EXPECT_EQ(DECODE_DONE, cat_decode(m_input, DECODE_DONE));
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("Decoding cat-output.txt", output);
    EXPECT_EQ("first line\nsecond line\n", file_contents(m_output_dir / "cat-output.txt"));
}

TEST_F(CatDecodeTest, copiesArticleInputToDecodedFileUntilBoundary)
{
    write_input("first line\n--part\nsecond line\n");
    g_art_input.fp = m_input;

    MimeSection parent{};
    parent.m_boundary = "part";
    parent.m_boundary_len = 4;
    m_mime_section.m_prev = &parent;

    testing::internal::CaptureStdout();
    EXPECT_EQ(DECODE_MAYBE_DONE, cat_decode(nullptr, DECODE_START));
    EXPECT_EQ(DECODE_DONE, cat_decode(nullptr, DECODE_DONE));
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("Decoding cat-output.txt", output);
    EXPECT_EQ("first line\n", file_contents(m_output_dir / "cat-output.txt"));
}
