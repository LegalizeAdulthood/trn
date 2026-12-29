// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_TESTS_SUPPORT_SOURCE_FILE_TEST_H
#define TRN_TESTS_SUPPORT_SOURCE_FILE_TEST_H

#include <gtest/gtest.h>

#include <filesystem>

namespace test_support
{

class SourceFileTest : public testing::Test
{
protected:
    void SetUp() override;
    void TearDown() override;

    std::filesystem::path m_output_dir;
};

} // namespace test_support

#endif
