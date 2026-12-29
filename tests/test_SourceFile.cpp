// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/SourceFile.h>
//
#include <support/mock_env.h>
#include <support/MockNNTPConnection.h>
#include <support/MockNntpServer.h>
#include <support/SourceFileTest.h>

#include <config/common.h>
#include <nntp/nntpinit.h>
#include <trn/datasrc.h>
#include <trn/hash.h>
#include <trn/terminal.h>
#include <util/env.h>

#include <boost/asio/error.hpp>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <memory>
#include <ostream>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <vector>

namespace
{

namespace fs = std::filesystem;
using test_support::SourceFileTest;

class SourceFileOwner
{
public:
    SourceFileOwner()
    {
        m_source.m_hp = new HashTable(17, nullptr);
    }

    SourceFileOwner(const SourceFileOwner &) = delete;
    SourceFileOwner &operator=(const SourceFileOwner &) = delete;

    ~SourceFileOwner()
    {
        m_source.close();
    }

    SourceFile &get()
    {
        return m_source;
    }

private:
    SourceFile m_source{};
};

class SourceFileStoredLinesTest : public testing::Test
{
protected:
    SourceFileOwner m_owner;
    SourceFile     &m_source{m_owner.get()};
};

class SourceFileRemoteOpenTest : public SourceFileTest
{
protected:
    void SetUp() override
    {
        SourceFileTest::SetUp();
        m_old_nntp_link = g_nntp.link;
        m_old_net_speed = g_net_speed;
        g_nntp.gets_clear_buffer();

        m_connection = std::make_shared<testing::StrictMock<MockNNTPConnection>>();
        g_nntp.link.connection = m_connection;
        g_nntp.link.flags = NNTP_NEW_CMD_OK;
        g_net_speed = 1;
    }

    void TearDown() override
    {
        g_nntp.link.connection.reset();
        g_nntp.link = m_old_nntp_link;
        g_net_speed = m_old_net_speed;
        g_nntp.gets_clear_buffer();
        SourceFileTest::TearDown();
    }

    NNTPLink                                                 m_old_nntp_link{};
    int                                                      m_old_net_speed{};
    std::shared_ptr<testing::StrictMock<MockNNTPConnection>> m_connection;
};

} // namespace

TEST(SourceFileAppendTest, storesNormalizedLineAndReturnsStoredStorage)
{
    SourceFileOwner            source_file_owner;
    SourceFile                &source_file = source_file_owner.get();
    constexpr std::string_view line{"comp.lang.c++     C++ language discussion"};
    const int                  key_len = static_cast<int>(line.find(' '));

    const std::string_view stored_line = source_file.append(line, key_len);

    ASSERT_EQ(1U, source_file.m_lines.size());
    EXPECT_EQ(source_file.m_lines.back().data(), stored_line.data());
    EXPECT_EQ("comp.lang.c++ C++ language discussion\n", stored_line);
    EXPECT_EQ("comp.lang.c++ C++ language discussion\n", source_file.m_lines.back());
    EXPECT_EQ("C++ language discussion\n", std::string_view{stored_line.data() + key_len + 1});
}

TEST(SourceFileAppendTest, normalizesGreySpaceInDescription)
{
    SourceFileOwner            source_file_owner;
    SourceFile                &source_file = source_file_owner.get();
    constexpr std::string_view line{"comp.lang.apl APL\tdiscussion"};
    const int                  key_len = static_cast<int>(line.find(' '));

    const std::string_view stored_line = source_file.append(line, key_len);

    ASSERT_EQ(1U, source_file.m_lines.size());
    EXPECT_EQ("comp.lang.apl APL discussion\n", stored_line);
    EXPECT_EQ("comp.lang.apl APL discussion\n", source_file.m_lines.back());
}

TEST_F(SourceFileStoredLinesTest, anAbsentIndexIsUnavailableWithoutVisitingLines)
{
    m_source.close();
    bool visited = false;

    const bool available = m_source.visit_stored_lines([&visited](std::string_view) { visited = true; });

    EXPECT_FALSE(available);
    EXPECT_FALSE(visited);
}

TEST_F(SourceFileStoredLinesTest, anEmptyIndexIsAvailableWithoutVisitingLines)
{
    bool visited = false;

    const bool available = m_source.visit_stored_lines([&visited](std::string_view) { visited = true; });

    EXPECT_TRUE(available);
    EXPECT_FALSE(visited);
}

TEST_F(SourceFileStoredLinesTest, visitsEveryLineInStoredOrder)
{
    (void) m_source.append("bc 1 1 y\n", 2);
    (void) m_source.append("ad 1 1 y\n", 2);
    (void) m_source.append("a 1 1 y\n", 1);
    (void) m_source.append("bc 2 1 y\n", 2);
    const SourceFile        &source = m_source;
    std::vector<std::string> lines;

    const bool available = source.visit_stored_lines([&lines](std::string_view line) { lines.emplace_back(line); });

    EXPECT_TRUE(available);
    EXPECT_EQ((std::vector<std::string>{"bc 1 1 y\n", "ad 1 1 y\n", "a 1 1 y\n", "bc 2 1 y\n"}), lines);
}

TEST_F(SourceFileTest, openReadsLinesFromLocalFile)
{
    const fs::path source_path = m_output_dir / "active";
    std::ofstream{source_path} << "comp.lang.apl 0000000001 0000000001 y\n"
                               << "comp.lang.c++ 0000000002 0000000001 y\n";
    SourceFileOwner source_file_owner;
    SourceFile     &source_file = source_file_owner.get();

    const int result = source_file.open(source_path, "", "");

    ASSERT_EQ(1, result);
    ASSERT_EQ(2U, source_file.m_lines.size());
    EXPECT_EQ("comp.lang.apl 0000000001 0000000001 y\n", source_file.m_lines[0]);
    EXPECT_EQ("comp.lang.c++ 0000000002 0000000001 y\n", source_file.m_lines[1]);
    EXPECT_EQ(0L, source_file.m_line_positions[0]);
}

TEST_F(SourceFileTest, openNormalizesUnterminatedLocalLine)
{
    const fs::path source_path = m_output_dir / "newsgroups";
    std::ofstream{source_path} << "comp.lang.apl     APL discussion";
    SourceFileOwner source_file_owner;
    SourceFile     &source_file = source_file_owner.get();

    const int result = source_file.open(source_path, "", "");

    ASSERT_EQ(1, result);
    ASSERT_EQ(1U, source_file.m_lines.size());
    EXPECT_EQ("comp.lang.apl APL discussion\n", source_file.m_lines[0]);
    EXPECT_EQ(0L, source_file.m_line_positions[0]);
}

TEST_F(SourceFileTest, openPreservesLongLocalLine)
{
    const fs::path    source_path = m_output_dir / "newsgroups";
    const std::string description(LINE_BUF_LEN, 'x');
    std::ofstream{source_path} << "comp.lang.apl " << description << '\n';
    SourceFileOwner source_file_owner;
    SourceFile     &source_file = source_file_owner.get();

    const int result = source_file.open(source_path, "", "");

    ASSERT_EQ(1, result);
    ASSERT_EQ(1U, source_file.m_lines.size());
    EXPECT_EQ("comp.lang.apl " + description + '\n', source_file.m_lines[0]);
    EXPECT_EQ(0L, source_file.m_line_positions[0]);
}

TEST_F(SourceFileRemoteOpenTest, openFetchesRemoteLinesFromServer)
{
    const fs::path  source_path = m_output_dir / "active";
    SourceFileOwner source_file_owner;
    SourceFile     &source_file = source_file_owner.get();
    source_file.m_refetch_secs = DEFAULT_REFETCH_SECS;
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("LIST"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_))
        .WillOnce(testing::Return("215 list follows"))
        .WillOnce(testing::Return("comp.lang.apl 10 1 y"))
        .WillOnce(testing::Return("comp.lang.c++ 20 1 y"))
        .WillOnce(testing::Return("."));

    testing::internal::CaptureStdout();
    const int result = source_file.open(source_path, "active", "news.example");
    (void) testing::internal::GetCapturedStdout();

    EXPECT_EQ(2, result);
    ASSERT_EQ(2U, source_file.m_lines.size());
    EXPECT_EQ("comp.lang.apl 10 1 y\n", source_file.m_lines[0]);
    EXPECT_EQ("comp.lang.c++ 20 1 y\n", source_file.m_lines[1]);
}

TEST_F(SourceFileRemoteOpenTest, aRefusedListLeavesThePreviousCacheReadable)
{
    const fs::path    path = m_output_dir / "active";
    const std::string original{"comp.old 10 1 y\n"};
    std::ofstream{path} << original;
    SourceFileOwner owner;
    SourceFile     &source = owner.get();
    ASSERT_EQ(1, source.open(path, "", ""));
    source.m_refetch_secs = DEFAULT_REFETCH_SECS;
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("LIST"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_)).WillOnce(testing::Return("502 permission denied"));

    const int result = source.open(path, "active", "news.example");

    EXPECT_EQ(0, result);
    const SourceFile::Line cached = source.lookup("comp.old");
    ASSERT_NE(nullptr, cached.text);
    EXPECT_EQ(original, *cached.text);
    std::ifstream saved{path};
    std::string   line;
    ASSERT_TRUE(std::getline(saved, line));
    EXPECT_EQ("comp.old 10 1 y", line);
}

TEST_F(SourceFileRemoteOpenTest, anInterruptedListDoesNotReplaceThePreviousCache)
{
    const fs::path path = m_output_dir / "active";
    std::ofstream{path} << "comp.old 10 1 y\n";
    SourceFileOwner owner;
    SourceFile     &source = owner.get();
    ASSERT_EQ(1, source.open(path, "", ""));
    source.m_refetch_secs = DEFAULT_REFETCH_SECS;
    const std::time_t previous_fetch = source.m_last_fetch;
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("LIST"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_))
        .WillOnce(testing::Return("215 list follows"))
        .WillOnce(testing::Return("comp.partial 10 1 y"))
        .WillOnce(testing::Invoke(
            [](error_code_t &error)
            {
                error = boost::asio::error::eof;
                return std::string{};
            }));

    const int result = source.open(path, "active", "news.example");

    EXPECT_EQ(0, result);
    EXPECT_EQ(previous_fetch, source.m_last_fetch);
    ASSERT_NE(nullptr, source.m_hp);
    EXPECT_NE(nullptr, source.lookup("comp.old").text);
    EXPECT_EQ(nullptr, source.lookup("comp.partial").text);
    std::ifstream saved{path};
    std::string   line;
    ASSERT_TRUE(std::getline(saved, line));
    EXPECT_EQ("comp.old 10 1 y", line);
}

TEST_F(SourceFileRemoteOpenTest, openFetchesRemoteLinesFromMockServer)
{
    const fs::path  source_path = m_output_dir / "active";
    SourceFileOwner source_file_owner;
    SourceFile     &source_file = source_file_owner.get();
    source_file.m_refetch_secs = DEFAULT_REFETCH_SECS;

    MockNntpServer server;
    server.expect_capabilities({"VERSION 2", "MODE-READER"});
    server.expect_mode_reader();
    server.expect_capabilities({"VERSION 2", "READER", "LIST ACTIVE NEWSGROUPS"});
    server.expect_list({"comp.lang.apl 10 1 y", "comp.lang.c++ 20 1 y"});
    server.expect_quit();
    server.start();

    init_nntp();
    g_nntp.link.connection.reset();
    g_nntp.link.port_number = server.port();
    g_nntp.link.flags = NNTP_NEW_CMD_OK;

    ASSERT_EQ(1, nntp_connect("127.0.0.1", false));
    testing::internal::CaptureStdout();
    const int result = source_file.open(source_path, "active", "127.0.0.1");
    (void) testing::internal::GetCapturedStdout();

    EXPECT_EQ(2, result);
    ASSERT_EQ(2U, source_file.m_lines.size());
    EXPECT_EQ("comp.lang.apl 10 1 y\n", source_file.m_lines[0]);
    EXPECT_EQ("comp.lang.c++ 20 1 y\n", source_file.m_lines[1]);

    g_nntp.close(true);
    server.verify();
}

TEST_F(SourceFileTest, endAppendUpdatesCachedFileTimestamp)
{
    const fs::path source_path = m_output_dir / "active";
    std::ofstream{source_path} << "comp.lang.apl 0000000001 0000000001 y\n";
    SourceFileOwner source_file_owner;
    SourceFile     &source_file = source_file_owner.get();
    source_file.m_fp = std::fopen(source_path.string().c_str(), "r+");
    ASSERT_NE(nullptr, source_file.m_fp);
    source_file.m_refetch_secs = DEFAULT_REFETCH_SECS;
    source_file.m_last_fetch = 946684800;

    source_file.end_append(source_path);

    struct stat file_stat;
    ASSERT_EQ(0, stat(source_path.string().c_str(), &file_stat));
    EXPECT_EQ(source_file.m_last_fetch, file_stat.st_mtime);
}

TEST_F(SourceFileTest, closeRemovesTemporaryRemoteFiles)
{
    const fs::path active_path = m_output_dir / "active";
    const fs::path group_desc_path = m_output_dir / "newsgroups";
    std::ofstream{active_path} << "comp.lang.apl 0000000001 0000000001 y\n";
    std::ofstream{group_desc_path} << "comp.lang.apl APL discussion\n";
    DataSource data_source{};
    data_source.m_flags = DF_REMOTE | DF_TMP_ACTIVE_FILE | DF_TMP_GROUP_DESC;
    data_source.m_extra_name = active_path.generic_string();
    data_source.m_group_desc = group_desc_path.generic_string();

    data_source.close();

    EXPECT_FALSE(fs::exists(active_path));
    EXPECT_FALSE(fs::exists(group_desc_path));
}

TEST_F(SourceFileTest, findGroupDescClearsMissingTemporaryGroupDescription)
{
    const fs::path group_desc_path = m_output_dir / "missing-newsgroups";
    DataSource     data_source{};
    data_source.m_flags = DF_TMP_GROUP_DESC;
    data_source.m_group_desc = group_desc_path.generic_string();

    EXPECT_TRUE(data_source.find_group_desc("comp.lang.apl").empty());

    EXPECT_TRUE(data_source.m_group_desc.empty());
    EXPECT_FALSE(data_source.m_flags & DF_TMP_GROUP_DESC);
}
