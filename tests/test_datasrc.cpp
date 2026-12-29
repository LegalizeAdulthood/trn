// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/datasrc.h>
//
#include <support/mock_env.h>
#include <support/MockNNTPConnection.h>
#include <support/SourceFileTest.h>

#include <config/common.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <util/env.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <ostream>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <tuple>
#include <vector>

namespace
{

namespace fs = std::filesystem;
using test_support::SourceFileTest;

class DataSourceFindActiveGroupTest : public SourceFileTest
{
protected:
    void SetUp() override
    {
        SourceFileTest::SetUp();
        m_old_data_source = g_data_source;
        m_old_nntp_link = g_nntp.link;
        g_data_source = nullptr;
        g_nntp.gets_clear_buffer();
        m_source_path = m_output_dir / "active";
        std::ofstream{m_source_path} << "comp.lang.apl 0000000001 0000000001 y\n";
        ASSERT_EQ(1, m_data_source.m_act_sf.open(m_source_path, "", ""));
    }

    void TearDown() override
    {
        m_data_source.m_act_sf.close();
        g_data_source = m_old_data_source;
        g_nntp.link = m_old_nntp_link;
        g_nntp.gets_clear_buffer();
        SourceFileTest::TearDown();
    }

    fs::path                                                 m_source_path;
    DataSource                                               m_data_source{};
    DataSource                                              *m_old_data_source{};
    NNTPLink                                                 m_old_nntp_link{};
    std::shared_ptr<testing::StrictMock<MockNNTPConnection>> m_connection;
};

class FindCloseMatchTest : public SourceFileTest
{
protected:
    void SetUp() override
    {
        SourceFileTest::SetUp();
        m_saved_data_sources.swap(g_data_sources);
        m_old_data_source = g_data_source;
        m_old_newsgroup_name = g_newsgroup_name;
        m_old_newsgroup_dir = g_newsgroup_dir;
        m_old_verbose = g_verbose;
        g_data_source = nullptr;
        g_verbose = false;
        g_data_sources.reserve(2);
    }

    void TearDown() override
    {
        for (DataSource &source : g_data_sources)
        {
            source.m_act_sf.close();
        }
        g_data_sources.clear();
        m_saved_data_sources.swap(g_data_sources);
        g_data_source = m_old_data_source;
        g_newsgroup_name = m_old_newsgroup_name;
        g_newsgroup_dir = m_old_newsgroup_dir;
        g_verbose = m_old_verbose;
        SourceFileTest::TearDown();
    }

    void add_active_source(std::string_view active_line)
    {
        const fs::path source_path = m_output_dir / ("active-" + std::to_string(g_data_sources.size()));
        std::ofstream{source_path} << active_line;
        g_data_sources.emplace_back();
        DataSource &source = g_data_sources.back();
        source.m_flags = DF_OPEN;
        ASSERT_EQ(1, source.m_act_sf.open(source_path, "", ""));
    }

    std::vector<DataSource> m_saved_data_sources;
    DataSource             *m_old_data_source{};
    std::string             m_old_newsgroup_name;
    std::string             m_old_newsgroup_dir;
    bool                    m_old_verbose{};
};

class DataSourceInitTest : public SourceFileTest
{
protected:
    void SetUp() override
    {
        SourceFileTest::SetUp();
        m_saved_data_sources.swap(g_data_sources);
        m_old_data_source = g_data_source;
        m_old_dot_dir = g_dot_dir;
        m_old_trn_dir = g_trn_dir;
        m_old_lib = g_lib;
        m_old_rn_lib = g_rn_lib;
        m_old_tmp_dir = g_tmp_dir;
        m_old_trn_access_text = g_trn_access_text;
        m_old_nntp_auth_file = g_nntp_auth_file;
        m_old_def_refetch_secs = g_def_refetch_secs;
        g_data_source = nullptr;
        g_dot_dir = m_output_dir.generic_string();
        g_trn_dir = m_output_dir.generic_string();
        g_lib = m_output_dir.generic_string();
        g_rn_lib = m_output_dir.generic_string();
        g_tmp_dir = m_output_dir.generic_string();
        g_trn_access_text.clear();
        g_nntp_auth_file.clear();
        g_def_refetch_secs = DEFAULT_REFETCH_SECS;
    }

    void TearDown() override
    {
        data_source_finalize();
        g_data_sources.clear();
        m_saved_data_sources.swap(g_data_sources);
        g_data_source = m_old_data_source;
        g_dot_dir = m_old_dot_dir;
        g_trn_dir = m_old_trn_dir;
        g_lib = m_old_lib;
        g_rn_lib = m_old_rn_lib;
        g_tmp_dir = m_old_tmp_dir;
        g_trn_access_text = m_old_trn_access_text;
        g_nntp_auth_file = m_old_nntp_auth_file;
        g_def_refetch_secs = m_old_def_refetch_secs;
        SourceFileTest::TearDown();
    }

    trn::testing::MockEnvironment m_env;
    std::vector<DataSource>       m_saved_data_sources;
    DataSource                   *m_old_data_source{};
    std::string                   m_old_dot_dir;
    std::string                   m_old_trn_dir;
    std::string                   m_old_lib;
    std::string                   m_old_rn_lib;
    std::string                   m_old_tmp_dir;
    std::string                   m_old_trn_access_text;
    std::string                   m_old_nntp_auth_file;
    std::time_t                   m_old_def_refetch_secs{};
};

class AccessPolicyInitTest : public DataSourceInitTest
{
protected:
    void SetUp() override;
};

void AccessPolicyInitTest::SetUp()
{
    DataSourceInitTest::SetUp();
    m_env.expect_no_envar("NNTPSERVER");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");
}

struct TlsPolicyField
{
    const char *name;
    bool NNTPLink::*member;
    bool            expected;
};

void PrintTo(const TlsPolicyField &value, std::ostream *stream)
{
    *stream << value.name;
}

class DataSourceTlsPolicyTest : public AccessPolicyInitTest,
                                public testing::WithParamInterface<std::tuple<bool, TlsPolicyField>>
{
protected:
    void SetUp() override;
};

void DataSourceTlsPolicyTest::SetUp()
{
    AccessPolicyInitTest::SetUp();
    std::ofstream{m_output_dir / "access"}
        << "[tls-policy]\nNNTP Server = news.example\n"
        << (std::get<0>(GetParam()) ? "STARTTLS = n\nRequire TLS For Auth = Y\nRequire TLS For Posting = y\n"
                                    : "STARTTLS = no\nRequire TLS For Auth = yes\nRequire TLS For Posting = yes\n");
}

class DataSourceModeratorPolicyTest : public AccessPolicyInitTest, public testing::WithParamInterface<std::string_view>
{
protected:
    void SetUp() override;
};

void DataSourceModeratorPolicyTest::SetUp()
{
    AccessPolicyInitTest::SetUp();
    std::ofstream{m_output_dir / "access"}
        << "[moderators]\nNNTP Server = news.example\nModerators File = " << GetParam() << '\n';
}

} // namespace

TEST_F(DataSourceFindActiveGroupTest, cachedLookupReturnsBorrowedLineAndFilePosition)
{
    const std::string first_line = m_data_source.m_act_sf.m_lines.front();
    const long        second_position = static_cast<long>(first_line.size());
    m_data_source.m_act_sf.close();
    std::ofstream{m_source_path, std::ios::binary} << first_line << "comp.lang.c++ 0000000002 0000000001 y\n";
    ASSERT_EQ(1, m_data_source.m_act_sf.open(m_source_path, "", ""));

    const SourceFile::Line line = m_data_source.m_act_sf.lookup("comp.lang.c++");

    ASSERT_NE(nullptr, line.text);
    ASSERT_EQ(2U, m_data_source.m_act_sf.m_lines.size());
    EXPECT_EQ(&m_data_source.m_act_sf.m_lines[1], line.text);
    EXPECT_EQ("comp.lang.c++ 0000000002 0000000001 y\n", *line.text);
    EXPECT_EQ(second_position, line.position);
}

TEST_F(DataSourceFindActiveGroupTest, cachedLookupReturnsNoLineForAnAbsentGroup)
{
    const SourceFile::Line line = m_data_source.m_act_sf.lookup("comp.missing");

    EXPECT_EQ(nullptr, line.text);
}

TEST_F(DataSourceFindActiveGroupTest, cachedVisitationPreservesHashAndCollisionOrder)
{
    (void) m_data_source.m_act_sf.append("bc 1 1 y\n", 2);
    (void) m_data_source.m_act_sf.append("ad 1 1 y\n", 2);
    (void) m_data_source.m_act_sf.append("a 1 1 y\n", 1);
    (void) m_data_source.m_act_sf.append("zzzz 1 1 y\n", 4);
    std::vector<std::string> lines;

    m_data_source.visit_active_groups([&lines](std::string_view line) { lines.emplace_back(line); });

    EXPECT_EQ((std::vector<std::string>{"a 1 1 y\n", "bc 1 1 y\n", "ad 1 1 y\n", "zzzz 1 1 y\n",
                                        "comp.lang.apl 0000000001 0000000001 y\n"}),
              lines);
}

TEST_F(DataSourceFindActiveGroupTest, returnsCachedActiveLine)
{
    m_data_source.m_flags = DF_REMOTE;
    m_data_source.m_act_sf.m_refetch_secs = DEFAULT_REFETCH_SECS;

    const std::string active_line = m_data_source.find_active_group("comp.lang.apl", ArticleNum{});

    EXPECT_EQ("comp.lang.apl 0000000001 0000000001 y\n", active_line);
}

TEST_F(DataSourceFindActiveGroupTest, returnsEmptyForMissingGroup)
{
    const std::string active_line = m_data_source.find_active_group("comp.lang.c++", ArticleNum{});

    EXPECT_TRUE(active_line.empty());
}

TEST_F(DataSourceFindActiveGroupTest, updatesCachedHighWaterMark)
{
    std::fclose(m_data_source.m_act_sf.m_fp);
    m_data_source.m_act_sf.m_fp = std::fopen(m_source_path.string().c_str(), "r+");
    ASSERT_NE(nullptr, m_data_source.m_act_sf.m_fp);
    m_data_source.m_flags = DF_REMOTE;
    m_data_source.m_act_sf.m_refetch_secs = DEFAULT_REFETCH_SECS;

    const std::string active_line = m_data_source.find_active_group("comp.lang.apl", ArticleNum{42});

    EXPECT_EQ("comp.lang.apl 0000000042 0000000001 y\n", active_line);
    EXPECT_EQ("comp.lang.apl 0000000042 0000000001 y\n", m_data_source.m_act_sf.m_lines[0]);
}

TEST_F(DataSourceFindActiveGroupTest, fetchesActiveLineFromServerList)
{
    std::fclose(m_data_source.m_act_sf.m_fp);
    m_data_source.m_act_sf.m_fp = std::fopen(m_source_path.string().c_str(), "r+");
    ASSERT_NE(nullptr, m_data_source.m_act_sf.m_fp);
    m_connection = std::make_shared<testing::StrictMock<MockNNTPConnection>>();
    m_data_source.m_flags = DF_REMOTE | DF_USE_LIST_ACTIVE;
    m_data_source.m_act_sf.m_refetch_secs = DEFAULT_REFETCH_SECS;
    m_data_source.m_nntp_link.connection = m_connection;
    m_data_source.m_nntp_link.flags = NNTP_NEW_CMD_OK;
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("LIST active comp.lang.apl"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_))
        .WillOnce(testing::Return("215 list follows"))
        .WillOnce(testing::Return("comp.lang.apl 0000000042 0000000007 y"))
        .WillOnce(testing::Return("."));

    const std::string active_line = m_data_source.find_active_group("comp.lang.apl", ArticleNum{});

    EXPECT_EQ("comp.lang.apl 0000000042 0000000007 y\n", active_line);
    EXPECT_EQ("comp.lang.apl 0000000042 0000000007 y\n", m_data_source.m_act_sf.m_lines[0]);
}

TEST_F(DataSourceInitTest, createsDefaultRemoteSourceFromNntpServer)
{
    m_env.expect_env("NNTPSERVER", "news.example");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    ASSERT_EQ(1U, g_data_sources.size());
    const DataSource &source = g_data_sources.front();
    EXPECT_EQ("default", source.m_name);
    EXPECT_EQ("news.example", source.m_news_id);
    EXPECT_TRUE(source.m_flags & DF_DEFAULT);
    EXPECT_TRUE(source.m_flags & DF_REMOTE);
}

TEST_F(DataSourceInitTest, usesDefaultNntpNewsSourceMode)
{
    m_env.expect_no_envar("NNTPSERVER");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    const DataSource *source = get_data_source("default");
    ASSERT_NE(nullptr, source);
    EXPECT_EQ("news.gmane.io", source->m_news_id);
    EXPECT_TRUE(source->m_flags & DF_DEFAULT);
    EXPECT_TRUE(source->m_flags & DF_REMOTE);
    EXPECT_TRUE(source->m_flags & DF_TMP_ACTIVE_FILE);
    EXPECT_TRUE(source->m_flags & DF_TMP_GROUP_DESC);
    EXPECT_EQ(m_output_dir, fs::path{source->m_spool_dir});
    EXPECT_EQ(m_output_dir, fs::path{source->m_extra_name}.parent_path());
    EXPECT_EQ(m_output_dir, fs::path{source->m_group_desc}.parent_path());
}

TEST_F(DataSourceInitTest, usesDefaultAccessFile)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "comp.lang.apl 0000000001 0000000001 y\n";
    std::ofstream{m_output_dir / "access.def"} << "[test-default]\n"
                                               << "Active File = " << active_path.generic_string() << "\n";
    m_env.expect_no_envar("NNTPSERVER");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    const DataSource *source = get_data_source("test-default");
    ASSERT_NE(nullptr, source);
    EXPECT_EQ(active_path.generic_string(), source->m_news_id);
}

TEST_F(DataSourceInitTest, usesLocalNewsSourceModeFromAccessFile)
{
    const fs::path active_path = m_output_dir / "active";
    const fs::path spool_path = m_output_dir / "local-spool";
    fs::create_directories(spool_path);
    std::ofstream{active_path} << "comp.lang.apl 0000000001 0000000001 y\n";
    std::ofstream{m_output_dir / "access"} << "[test-local]\n"
                                           << "Active File = " << active_path.generic_string() << "\n"
                                           << "Spool Dir = " << spool_path.generic_string() << "\n";
    m_env.expect_no_envar("NNTPSERVER");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    const DataSource *source = get_data_source("test-local");
    ASSERT_NE(nullptr, source);
    EXPECT_FALSE(source->m_flags & DF_REMOTE);
    EXPECT_EQ(active_path.generic_string(), source->m_news_id);
    EXPECT_EQ(spool_path.generic_string(), source->m_spool_dir);
}

TEST_F(DataSourceInitTest, missingLocalGroupDescriptionClearsFallbackPath)
{
    const fs::path active_path = m_output_dir / "active";
    const fs::path group_desc_path = m_output_dir / "newsgroups";
    const fs::path spool_path = m_output_dir / "local-spool";
    fs::create_directories(spool_path);
    std::ofstream{active_path} << "comp.lang.apl 0000000001 0000000001 y\n";
    std::ofstream{m_output_dir / "access"} << "[test-local]\n"
                                           << "Active File = " << active_path.generic_string() << "\n"
                                           << "Spool Dir = " << spool_path.generic_string() << "\n";
    ASSERT_FALSE(fs::exists(group_desc_path));
    m_env.expect_no_envar("NNTPSERVER");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    DataSource *source = get_data_source("test-local");
    ASSERT_NE(nullptr, source);
    EXPECT_FALSE(source->m_flags & DF_REMOTE);
    EXPECT_EQ(group_desc_path.generic_string(), source->m_group_desc);

    EXPECT_TRUE(source->find_group_desc("comp.lang.apl").empty());

    EXPECT_TRUE(source->m_group_desc.empty());
    EXPECT_FALSE(source->m_flags & DF_TMP_GROUP_DESC);
}

TEST_F(DataSourceInitTest, usesBothNewsSourceModeFromAccessFile)
{
    const fs::path spool_path = m_output_dir / "local-spool";
    fs::create_directories(spool_path);
    std::ofstream{m_output_dir / "access"} << "[test-both]\n"
                                           << "NNTP Server = news.example\n"
                                           << "Spool Dir = " << spool_path.generic_string() << "\n";
    m_env.expect_no_envar("NNTPSERVER");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    const DataSource *source = get_data_source("test-both");
    ASSERT_NE(nullptr, source);
    EXPECT_TRUE(source->m_flags & DF_REMOTE);
    EXPECT_TRUE(source->m_flags & DF_TMP_ACTIVE_FILE);
    EXPECT_EQ("news.example", source->m_news_id);
    EXPECT_EQ(spool_path.generic_string(), source->m_spool_dir);
}

TEST_F(DataSourceInitTest, usesConfiguredGroupDescription)
{
    const fs::path active_path = m_output_dir / "active";
    const fs::path group_desc_path = m_output_dir / "configured-newsgroups";
    std::ofstream{active_path} << "comp.lang.apl 0000000001 0000000001 y\n";
    std::ofstream{m_output_dir / "access"} << "[test-configured]\n"
                                           << "Active File = " << active_path.generic_string() << "\n"
                                           << "Group Desc = " << group_desc_path.generic_string() << "\n";
    m_env.expect_no_envar("NNTPSERVER");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    const DataSource *source = get_data_source("test-configured");
    ASSERT_NE(nullptr, source);
    EXPECT_EQ(group_desc_path.generic_string(), source->m_group_desc);
}

TEST_F(DataSourceInitTest, usesRemoteOverviewForDefaultOverviewDirectory)
{
    m_env.expect_no_envar("NNTPSERVER");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    const DataSource *source = get_data_source("default");
    ASSERT_NE(nullptr, source);
    EXPECT_TRUE(source->m_flags & DF_REMOTE);
    EXPECT_TRUE(source->m_over_dir.empty());
    EXPECT_TRUE(source->m_over_fmt.empty());
    EXPECT_TRUE(source->m_flags & DF_TRY_OVERVIEW);
}

TEST_F(DataSourceInitTest, usesConfiguredOverviewDirectory)
{
    const fs::path active_path = m_output_dir / "active";
    const fs::path overview_path = m_output_dir / "configured-overview";
    std::ofstream{active_path} << "comp.lang.apl 0000000001 0000000001 y\n";
    std::ofstream{m_output_dir / "access"} << "[test-configured]\n"
                                           << "Active File = " << active_path.generic_string() << "\n"
                                           << "Overview Dir = " << overview_path.generic_string() << "\n";
    m_env.expect_no_envar("NNTPSERVER");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    const DataSource *source = get_data_source("test-configured");
    ASSERT_NE(nullptr, source);
    EXPECT_EQ(overview_path.generic_string(), source->m_over_dir);
    EXPECT_TRUE(source->m_flags & DF_TRY_OVERVIEW);
}

TEST_F(DataSourceInitTest, readsForceAuthFromEnvironment)
{
    m_env.expect_env("NNTPSERVER", "news.example");
    m_env.expect_env("NNTP_FORCE_AUTH", "yes");

    data_source_init();

    ASSERT_EQ(1U, g_data_sources.size());
    const DataSource &source = g_data_sources.front();
    EXPECT_TRUE(source.m_nntp_link.flags & NNTP_FORCE_AUTH_NEEDED);
}

TEST_P(DataSourceTlsPolicyTest, readsTheConfiguredPolicyField)
{
    data_source_init();

    const DataSource *source = get_data_source("tls-policy");
    ASSERT_NE(nullptr, source);
    const TlsPolicyField &field = std::get<1>(GetParam());
    EXPECT_EQ(field.expected, source->m_nntp_link.*field.member);
}

INSTANTIATE_TEST_SUITE_P(LongAndShortValues, DataSourceTlsPolicyTest,
                         testing::Combine(testing::Bool(),
                                          testing::Values(TlsPolicyField{"STARTTLS", &NNTPLink::allow_starttls, false},
                                                          TlsPolicyField{"Require TLS For Auth",
                                                                         &NNTPLink::require_tls_for_auth, true},
                                                          TlsPolicyField{"Require TLS For Posting",
                                                                         &NNTPLink::require_tls_for_posting, true})));

TEST_F(DataSourceInitTest, expandsModeratorFileFromAccessFile)
{
    std::ofstream{m_output_dir / "access"} << "[moderators]\nNNTP Server = news.example\n"
                                              "Moderators File = %./local-moderators\n";
    m_env.expect_no_envar("NNTPSERVER");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    const DataSource *source = get_data_source("moderators");
    ASSERT_NE(nullptr, source);
    EXPECT_EQ((m_output_dir / "local-moderators").generic_string(), source->m_moderators_file);
}

TEST_F(DataSourceInitTest, defaultsModeratorFileBesideLocalActiveFile)
{
    const fs::path active = m_output_dir / "active";
    std::ofstream{m_output_dir / "access"} << "[moderators]\nActive File = " << active.generic_string() << '\n';
    m_env.expect_no_envar("NNTPSERVER");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    const DataSource *source = get_data_source("moderators");
    ASSERT_NE(nullptr, source);
    EXPECT_EQ((m_output_dir / "moderators").generic_string(), source->m_moderators_file);
}

TEST_P(DataSourceModeratorPolicyTest, preservesTheModeratorFilePolicy)
{
    data_source_init();

    const DataSource *source = get_data_source("moderators");
    ASSERT_NE(nullptr, source);
    EXPECT_EQ(GetParam(), source->m_moderators_file);
}

INSTANTIATE_TEST_SUITE_P(DisabledAndRemote, DataSourceModeratorPolicyTest,
                         testing::Values(std::string_view{"none"}, std::string_view{"remote"}));

TEST_F(DataSourceInitTest, readsImplicitTlsFromAccessFile)
{
    std::ofstream{m_output_dir / "access"} << "[implicit-tls]\n"
                                              "NNTP Server = news.example;5563\n"
                                              "Implicit TLS = Y\n"
                                              "STARTTLS = no\n";
    m_env.expect_no_envar("NNTPSERVER");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    const DataSource *source = get_data_source("implicit-tls");
    ASSERT_NE(nullptr, source);
    EXPECT_EQ("news.example", source->m_news_id);
    EXPECT_EQ(5563, source->m_nntp_link.port_number);
    EXPECT_TRUE(source->m_nntp_link.implicit_tls);
    EXPECT_EQ(NntpSecurity::CLEAR_TEXT, source->m_nntp_link.security);
    EXPECT_FALSE(source->m_nntp_link.allow_starttls);
}

TEST_F(DataSourceInitTest, readsNntpAuthFileForRemoteSource)
{
    std::ofstream{m_output_dir / ".nntpauth"} << "reader\n"
                                              << "secret\n";
    m_env.expect_env("NNTPSERVER", "news.example");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    ASSERT_EQ(1U, g_data_sources.size());
    const DataSource &source = g_data_sources.front();
    EXPECT_EQ("reader", source.m_auth_user);
    EXPECT_EQ("secret", source.m_auth_pass);
}

TEST_F(DataSourceInitTest, disablesLegacyAuthFromAccessFile)
{
    std::ofstream{m_output_dir / "access"} << "[strict-auth]\n"
                                              "NNTP Server = news.example\n"
                                              "Allow Legacy Auth = n\n";
    m_env.expect_no_envar("NNTPSERVER");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    const DataSource *source = get_data_source("strict-auth");
    ASSERT_NE(nullptr, source);
    EXPECT_FALSE(source->m_nntp_link.allow_legacy_auth);
}

TEST_F(DataSourceInitTest, parsesNntpServerPort)
{
    m_env.expect_env("NNTPSERVER", "news.example;119");
    m_env.expect_no_envar("NNTP_FORCE_AUTH");

    data_source_init();

    ASSERT_EQ(1U, g_data_sources.size());
    const DataSource &source = g_data_sources.front();
    EXPECT_EQ("news.example", source.m_news_id);
    EXPECT_EQ(119, source.m_nntp_link.port_number);
}

TEST_F(FindCloseMatchTest, usesSingleCloseMatch)
{
    add_active_source("comp.lang.apl 10 1 y\n");
    set_newsgroup_name("comp.lang.apx");
    testing::internal::CaptureStdout();

    const int         result = find_close_match();
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(1, result);
    EXPECT_EQ("comp.lang.apl", g_newsgroup_name);
    EXPECT_EQ("comp/lang/apl", g_newsgroup_dir);
    EXPECT_EQ("(Using comp.lang.apl)\n", output);
    EXPECT_EQ("comp.lang.apl 10 1 y\n", g_data_sources.front().m_act_sf.m_lines.front());
}

TEST_F(FindCloseMatchTest, deduplicatesMatchesFromMultipleSources)
{
    add_active_source("comp.lang.apl 10 1 y\n");
    add_active_source("comp.lang.apl 10 1 y\n");
    set_newsgroup_name("comp.lang.apx");
    testing::internal::CaptureStdout();

    const int         result = find_close_match();
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(1, result);
    EXPECT_EQ("comp.lang.apl", g_newsgroup_name);
    EXPECT_EQ("(Using comp.lang.apl)\n", output);
}

TEST_F(FindCloseMatchTest, leavesNameUnchangedWhenNoMatchExists)
{
    add_active_source("comp.lang.apl 10 1 y\n");
    set_newsgroup_name("alt.binaries.example");
    testing::internal::CaptureStdout();

    const int         result = find_close_match();
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(0, result);
    EXPECT_EQ("alt.binaries.example", g_newsgroup_name);
    EXPECT_TRUE(output.empty());
}

TEST_F(FindCloseMatchTest, promptsForMultipleCloseMatches)
{
    add_active_source("comp.lang.apm 10 1 y\n"
                      "comp.lang.apl 10 1 y\n");
    set_newsgroup_name("comp.lang.apx");
    g_pushback.push('2');
    testing::internal::CaptureStdout();

    const int         result = find_close_match();
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(1, result);
    EXPECT_EQ("comp.lang.apl", g_newsgroup_name);
    EXPECT_NE(std::string::npos, output.find("  1.  comp.lang.apm\n"));
    EXPECT_NE(std::string::npos, output.find("  2.  comp.lang.apl\n"));
}
