// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/DataSource.h>
//
#include <support/mock_env.h>
#include <support/MockNNTPConnection.h>
#include <support/SourceFileTest.h>
#include <tests/test_config.h>

#include <config/common.h>
#include <trn/datasrc.h>
#include <trn/terminal.h>
#include <util/env.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <system_error>
#include <tuple>
#include <vector>

namespace
{

using namespace test_support;

class DataSourceFindGroupDescTest : public SourceFileTest
{
protected:
    void SetUp() override
    {
        SourceFileTest::SetUp();
        m_old_data_source = g_data_source;
        m_old_nntp_link = g_nntp.link;
        m_old_net_speed = g_net_speed;
        g_data_source = nullptr;
        g_nntp.gets_clear_buffer();

        m_connection = std::make_shared<testing::StrictMock<MockNNTPConnection>>();
        m_data_source.m_flags = DF_REMOTE | DF_TMP_GROUP_DESC;
        m_data_source.m_group_desc = (m_output_dir / "newsgroups").generic_string();
        m_data_source.m_desc_sf.m_refetch_secs = DEFAULT_REFETCH_SECS;
        m_data_source.m_nntp_link.connection = m_connection;
        m_data_source.m_nntp_link.flags = NNTP_NEW_CMD_OK;
        g_net_speed = 1;
    }

    void TearDown() override
    {
        m_data_source.m_desc_sf.close();
        g_data_source = m_old_data_source;
        g_nntp.link = m_old_nntp_link;
        g_net_speed = m_old_net_speed;
        g_nntp.gets_clear_buffer();
        SourceFileTest::TearDown();
    }

    DataSource                                               m_data_source{};
    DataSource                                              *m_old_data_source{};
    NNTPLink                                                 m_old_nntp_link{};
    int                                                      m_old_net_speed{};
    std::shared_ptr<testing::StrictMock<MockNNTPConnection>> m_connection;
};

class DataSourceOpenTest : public SourceFileTest
{
protected:
    void SetUp() override
    {
        SourceFileTest::SetUp();
        m_old_data_source = g_data_source;
        m_old_nntp_link = g_nntp.link;
        m_old_net_speed = g_net_speed;
        m_old_nntp_allow_timeout = g_nntp.allow_timeout;
        g_data_source = nullptr;
        g_nntp.gets_clear_buffer();

        m_connection = std::make_shared<testing::StrictMock<MockNNTPConnection>>();
        g_net_speed = 1;

        m_data_source.m_flags = DF_REMOTE;
        m_data_source.m_news_id = "news.example";
        m_data_source.m_extra_name = (m_output_dir / "active").generic_string();
        m_data_source.m_act_sf.m_refetch_secs = DEFAULT_REFETCH_SECS;
        m_data_source.m_nntp_link.connection = m_connection;
        m_data_source.m_nntp_link.flags = NNTP_NEW_CMD_OK;
    }

    void TearDown() override
    {
        g_nntp.link.connection.reset();
        m_data_source.m_nntp_link.connection.reset();
        m_data_source.close();
        g_data_source = m_old_data_source;
        g_nntp.link = m_old_nntp_link;
        g_net_speed = m_old_net_speed;
        g_nntp.allow_timeout = m_old_nntp_allow_timeout;
        g_nntp.gets_clear_buffer();
        SourceFileTest::TearDown();
    }

    DataSource                                               m_data_source{};
    DataSource                                              *m_old_data_source{};
    NNTPLink                                                 m_old_nntp_link{};
    int                                                      m_old_net_speed{};
    bool                                                     m_old_nntp_allow_timeout{};
    std::shared_ptr<testing::StrictMock<MockNNTPConnection>> m_connection;
};

} // namespace

TEST_F(DataSourceFindGroupDescTest, fetchesDescriptionFromServer)
{
    m_data_source.m_nntp_link.capabilities.available = true;
    m_data_source.m_nntp_link.capabilities.add("LIST ACTIVE NEWSGROUPS");
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("LIST NEWSGROUPS comp.lang.apl"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_))
        .WillOnce(testing::Return("215 list follows"))
        .WillOnce(testing::Return("comp.lang.apl APL discussion"))
        .WillOnce(testing::Return("."));

    const std::string_view description = m_data_source.find_group_desc("comp.lang.apl");

    EXPECT_EQ("APL discussion\n", description);
}

TEST_F(DataSourceFindGroupDescTest, fallsBackToXgtitleWithoutRepeatingRejectedList)
{
    testing::InSequence sequence;
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("LIST NEWSGROUPS comp.lang.apl"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_)).WillOnce(testing::Return("501 unknown LIST variant"));
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("XGTITLE comp.lang.apl"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_))
        .WillOnce(testing::Return("282 list follows"))
        .WillOnce(testing::Return("comp.lang.apl APL discussion"))
        .WillOnce(testing::Return("."));
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("XGTITLE comp.lang.c++"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_))
        .WillOnce(testing::Return("282 list follows"))
        .WillOnce(testing::Return("comp.lang.c++ C++ discussion"))
        .WillOnce(testing::Return("."));

    EXPECT_EQ("APL discussion\n", m_data_source.find_group_desc("comp.lang.apl"));
    EXPECT_EQ("C++ discussion\n", m_data_source.find_group_desc("comp.lang.c++"));
}

TEST_F(DataSourceFindGroupDescTest, doesNotProbeMissingDescriptionCapability)
{
    m_data_source.m_nntp_link.capabilities.available = true;
    m_data_source.m_nntp_link.capabilities.add("READER");

    EXPECT_TRUE(m_data_source.find_group_desc("comp.lang.apl").empty());
    EXPECT_TRUE(m_data_source.find_group_desc("comp.lang.c++").empty());
}

TEST_F(DataSourceFindGroupDescTest, returnsCachedDescription)
{
    const std::string_view group_name{"comp.lang.apl"};
    ASSERT_EQ(1, m_data_source.m_desc_sf.open({}, "", ""));
    (void) m_data_source.m_desc_sf.append("comp.lang.apl APL discussion\n", static_cast<int>(group_name.size()));

    const std::string_view description = m_data_source.find_group_desc(group_name);

    EXPECT_EQ("APL discussion\n", description);
}

TEST_F(DataSourceFindGroupDescTest, storesEmptyDescriptionForEmptyServerList)
{
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("LIST NEWSGROUPS comp.lang.apl"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_))
        .WillOnce(testing::Return("215 list follows"))
        .WillOnce(testing::Return("."));

    const std::string_view description = m_data_source.find_group_desc("comp.lang.apl");

    EXPECT_EQ("\n\n", description);
}

TEST_F(DataSourceOpenTest, importsActiveListWhenServerIgnoresControlPattern)
{
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("LIST active control"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_))
        .WillOnce(testing::Return("215 list follows"))
        .WillOnce(testing::Return("comp.lang.apl 10 1 y"))
        .WillOnce(testing::Return("comp.lang.c++ 20 1 y"))
        .WillOnce(testing::Return("."));

    testing::internal::CaptureStdout();
    const bool result = m_data_source.open();
    (void) testing::internal::GetCapturedStdout();

    EXPECT_TRUE(result);
    EXPECT_TRUE(m_data_source.m_flags & DF_OPEN);
    ASSERT_EQ(2U, m_data_source.m_act_sf.m_lines.size());
    EXPECT_EQ("comp.lang.apl 10 1 y\n", m_data_source.m_act_sf.m_lines[0]);
    EXPECT_EQ("comp.lang.c++ 20 1 y\n", m_data_source.m_act_sf.m_lines[1]);
}

namespace
{

class ModeratorSourceTest : public testing::Test
{
protected:
    void SetUp() override;
    void TearDown() override;
    void remote();

    DataSource                                               m_source{};
    std::filesystem::path                                    m_directory;
    std::shared_ptr<testing::StrictMock<MockNNTPConnection>> m_connection;
    DataSource                                              *m_old_source{};
    NNTPLink                                                 m_old_link{};
};

void ModeratorSourceTest::SetUp()
{
    const testing::TestInfo *info = testing::UnitTest::GetInstance()->current_test_info();
    m_directory = std::filesystem::path{TRN_TEST_TMP_DIR} / info->test_suite_name() / info->name();
    std::filesystem::create_directories(m_directory);
    m_source.m_moderators_file = (m_directory / "moderators").generic_string();
    m_old_source = g_data_source;
    m_old_link = g_nntp.link;
    g_data_source = nullptr;
    g_nntp.link = {};
    g_nntp.gets_clear_buffer();
    m_connection = std::make_shared<testing::StrictMock<MockNNTPConnection>>();
    m_source.m_nntp_link.connection = m_connection;
    m_source.m_nntp_link.flags = NNTP_NEW_CMD_OK;
}

void ModeratorSourceTest::TearDown()
{
    g_data_source = m_old_source;
    g_nntp.link = m_old_link;
    g_nntp.gets_clear_buffer();
    std::error_code error;
    std::filesystem::remove_all(m_directory, error);
}

void ModeratorSourceTest::remote()
{
    m_source.m_flags = DF_REMOTE;
    m_source.m_moderators_file.clear();
    m_source.m_nntp_link.capabilities.available = true;
    m_source.m_nntp_link.capabilities.add("LIST ACTIVE MODERATORS");
}

class LocalModeratorFallbackTest : public ModeratorSourceTest, public testing::WithParamInterface<bool>
{
protected:
    void SetUp() override;
};

void LocalModeratorFallbackTest::SetUp()
{
    ModeratorSourceTest::SetUp();
    if (GetParam())
    {
        std::ofstream{m_source.m_moderators_file} << "news.*:news@example.test\n";
    }
}

class RemoteModeratorFallbackTest : public ModeratorSourceTest, public testing::WithParamInterface<bool>
{
protected:
    void SetUp() override;
};

void RemoteModeratorFallbackTest::SetUp()
{
    ModeratorSourceTest::SetUp();
    remote();
    m_source.m_nntp_link.capabilities = {};
    if (GetParam())
    {
        m_source.m_nntp_link.capabilities.available = true;
        m_source.m_nntp_link.capabilities.add("LIST ACTIVE");
    }
}

struct ModeratorListCase
{
    const char              *name;
    std::vector<std::string> lines;
    std::string              expected;
};

void PrintTo(const ModeratorListCase &value, std::ostream *stream)
{
    *stream << value.name;
}

class ModeratorListTest : public ModeratorSourceTest, public testing::WithParamInterface<ModeratorListCase>
{
protected:
    void SetUp() override;

    std::vector<std::string> m_lines;
};

void ModeratorListTest::SetUp()
{
    ModeratorSourceTest::SetUp();
    remote();
    m_lines = GetParam().lines;
    testing::InSequence sequence;
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("LIST MODERATORS"), testing::_));
    for (const std::string &line : m_lines)
    {
        EXPECT_CALL(*m_connection, read_line(testing::_)).WillOnce(testing::Return(line));
    }
}

} // namespace

TEST_F(ModeratorSourceTest, readsLocalFileAndSeesUpdates)
{
    std::ofstream{m_source.m_moderators_file} << "comp.*:first@example.test\n";
    EXPECT_EQ("first@example.test", m_source.find_moderator("comp.test"));
    std::ofstream{m_source.m_moderators_file} << "comp.*:second@example.test\n";
    EXPECT_EQ("second@example.test", m_source.find_moderator("comp.test"));
}

TEST_P(LocalModeratorFallbackTest, fallsBackWithoutAMatchingLocalRule)
{
    const std::string recipient = m_source.find_moderator("comp.test");

    EXPECT_TRUE(recipient.empty());
}

INSTANTIATE_TEST_SUITE_P(MissingAndUnmatchedFiles, LocalModeratorFallbackTest, testing::Bool());

TEST_F(ModeratorSourceTest, advertisedRemoteListIsConsumedCompletely)
{
    remote();
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("LIST MODERATORS"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_))
        .WillOnce(testing::Return("215 moderator list follows"))
        .WillOnce(testing::Return("comp.*:%s@example.test"))
        .WillOnce(testing::Return("*:other@example.test"))
        .WillOnce(testing::Return("."));

    EXPECT_EQ("comp-test@example.test", m_source.find_moderator("comp.test"));
    EXPECT_EQ(nullptr, g_data_source);
    EXPECT_TRUE(m_source.m_nntp_link.flags & NNTP_NEW_CMD_OK);
}

TEST_P(RemoteModeratorFallbackTest, doesNotRequestAModeratorList)
{
    EXPECT_CALL(*m_connection, write_line(testing::_, testing::_)).Times(0);

    const std::string recipient = m_source.find_moderator("comp.test");

    EXPECT_TRUE(recipient.empty());
}

INSTANTIATE_TEST_SUITE_P(UnavailableAndUnadvertised, RemoteModeratorFallbackTest, testing::Bool());

TEST_F(ModeratorSourceTest, explicitFileOverridesRemoteList)
{
    const std::string file = m_source.m_moderators_file;
    remote();
    m_source.m_moderators_file = file;
    std::ofstream{file} << "comp.*:local@example.test\n";

    EXPECT_EQ("local@example.test", m_source.find_moderator("comp.test"));
}

TEST_F(ModeratorSourceTest, noneDisablesRemoteLookup)
{
    remote();
    m_source.m_moderators_file = "none";
    EXPECT_TRUE(m_source.find_moderator("comp.test").empty());
}

TEST_F(ModeratorSourceTest, rejectedRemoteListFallsBack)
{
    remote();
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("LIST MODERATORS"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_)).WillOnce(testing::Return("501 unsupported list"));

    EXPECT_TRUE(m_source.find_moderator("comp.test").empty());
    EXPECT_EQ(nullptr, g_data_source);
}

TEST_F(ModeratorSourceTest, incompleteRemoteListDoesNotPublishMatchingPrefix)
{
    remote();
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("LIST MODERATORS"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_))
        .WillOnce(testing::Return("215 list follows"))
        .WillOnce(testing::Return("comp.*:premature@example.test"))
        .WillOnce(testing::Invoke(
            [](error_code_t &error)
            {
                error = boost::system::errc::make_error_code(boost::system::errc::io_error);
                return std::string{};
            }));

    EXPECT_TRUE(m_source.find_moderator("comp.test").empty());
    EXPECT_EQ(nullptr, g_data_source);
}

TEST_P(ModeratorListTest, consumesTheListAndReturnsItsMatchingRecipient)
{
    const std::string recipient = m_source.find_moderator("comp.test");

    EXPECT_EQ(GetParam().expected, recipient);
}

INSTANTIATE_TEST_SUITE_P(LongRecordAndEmptyList, ModeratorListTest,
                         testing::Values(ModeratorListCase{"LongRecord",
                                                           {"215 list follows",
                                                            std::string(900, 'x') + ":ignored@example.test",
                                                            "comp.*:found@example.test", "."},
                                                           "found@example.test"},
                                         ModeratorListCase{"EmptyList", {"215 empty list follows", "."}, ""}));

TEST_F(ModeratorSourceTest, disconnectedRemoteFallsBack)
{
    remote();
    m_source.m_nntp_link.connection.reset();
    EXPECT_TRUE(m_source.find_moderator("comp.test").empty());
}
