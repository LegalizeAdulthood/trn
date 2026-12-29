// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/KillFileProcessor.h>
//
#include <support/mock_env.h>
#include <tests/test_config.h>

#include <trn/cache.h>
#include <trn/kfile.h>
#include <trn/ng.h>
#include <trn/terminal.h>

#include <gtest/gtest.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <system_error>

namespace
{

namespace fs = std::filesystem;

class KillFileCloseTest : public testing::TestWithParam<bool>
{
protected:
    void        SetUp() override;
    void        TearDown() override;
    std::FILE *&selected_reader()
    {
        return GetParam() ? m_processor.local_kfp : m_processor.global_kfp;
    }
    std::FILE *other_reader() const
    {
        return GetParam() ? m_processor.global_kfp : m_processor.local_kfp;
    }

    KillFileProcessor m_processor{};

private:
    fs::path m_output_dir;
};

void KillFileCloseTest::SetUp()
{
    const testing::TestInfo *info = testing::UnitTest::GetInstance()->current_test_info();
    m_output_dir = fs::path{TRN_TEST_TMP_DIR} / info->test_suite_name() / info->name();
    fs::create_directories(m_output_dir);

    m_processor.local_kfp = std::fopen((m_output_dir / "local").string().c_str(), "w+");
    ASSERT_NE(nullptr, m_processor.local_kfp);
    m_processor.global_kfp = std::fopen((m_output_dir / "global").string().c_str(), "w+");
    ASSERT_NE(nullptr, m_processor.global_kfp);
}

void KillFileCloseTest::TearDown()
{
    m_processor.close(KF_LOCAL);
    m_processor.close(KF_GLOBAL);

    std::error_code error;
    fs::remove_all(m_output_dir, error);
}

} // namespace

TEST_P(KillFileCloseTest, closesSelectedReader)
{
    m_processor.close(GetParam());

    EXPECT_EQ(nullptr, selected_reader());
}

TEST_P(KillFileCloseTest, leavesOtherReaderUnchanged)
{
    std::FILE *other = other_reader();

    m_processor.close(GetParam());

    EXPECT_EQ(other, other_reader());
}

TEST_P(KillFileCloseTest, ignoresUnopenedReader)
{
    std::fclose(selected_reader());
    selected_reader() = nullptr;

    m_processor.close(GetParam());

    EXPECT_EQ(nullptr, selected_reader());
}

TEST_P(KillFileCloseTest, ignoresAlreadyClosedReader)
{
    m_processor.close(GetParam());

    m_processor.close(GetParam());

    EXPECT_EQ(nullptr, selected_reader());
}

INSTANTIATE_TEST_SUITE_P(LocalAndGlobal, KillFileCloseTest, testing::Bool());
