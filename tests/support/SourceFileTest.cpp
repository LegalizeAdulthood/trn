// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <support/SourceFileTest.h>

#include <tests/test_config.h>

#include <system_error>

namespace test_support
{

void SourceFileTest::SetUp()
{
    const testing::TestInfo *test_info = testing::UnitTest::GetInstance()->current_test_info();
    m_output_dir = std::filesystem::path{TRN_TEST_TMP_DIR} / test_info->test_suite_name() / test_info->name();

    std::error_code error;
    std::filesystem::remove_all(m_output_dir, error);
    ASSERT_FALSE(error) << error.message();
    std::filesystem::create_directories(m_output_dir, error);
    ASSERT_FALSE(error) << error.message();
}

void SourceFileTest::TearDown()
{
    std::error_code error;
    std::filesystem::remove_all(m_output_dir, error);
}

} // namespace test_support
