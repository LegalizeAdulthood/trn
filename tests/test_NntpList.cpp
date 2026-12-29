// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <support/MockEnvironment.h>
#include <support/MockNntpServer.h>
#include <support/SourceFileTest.h>
#include <test_process_config.h>

#include <config/config.h>
#include <config/shell.h>
#include <trn/file-contents.h>

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

using NntpListTest = test_support::SourceFileTest;

TEST_F(NntpListTest, incompleteReplyPreservesThePreviousOutput)
{
    const std::filesystem::path output = m_output_dir / "active";
    std::ofstream{output} << "previous list\n";
    MockNntpServer server;
    server.expect_capabilities({"VERSION 2", "READER"});
    server.expect_incomplete_list("comp.lang.apl 2 1 y");
    server.start();
    ASSERT_GT(server.port(), 0);
    const std::string             server_name = "127.0.0.1:" + std::to_string(server.port());
    trn::testing::MockEnvironment env;
    env.expect_env("NNTPSERVER", server_name.c_str());
    env.expect_no_envar("NNTP_FORCE_AUTH");
    std::string command = quote_shell_filename(TRN_TEST_NNTPLIST) + " -o " + quote_shell_filename(output.string());
#ifdef _WIN32
    command = '"' + command + '"';
#endif

    const int result = launch_shell(SH, command, ShellOutput::DISCARD);
    server.verify();

    EXPECT_EQ(1, result);
    EXPECT_EQ("previous list\n", file_contents(output));
}
