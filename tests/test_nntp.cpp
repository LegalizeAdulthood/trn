// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <nntp/nntpclient.h>
//
#include <support/MockNNTPConnection.h>
#include <support/YencFixture.h>
#include <tests/test_config.h>

#include <config/common.h>
#include <trn/Article.h>
#include <trn/artio.h>
#include <trn/cache.h>
#include <trn/datasrc.h>
#include <trn/head.h>
#include <trn/init.h>
#include <trn/ngdata.h>
#include <trn/nntp.h>
#include <trn/yenc.h>

#include <boost/asio/error.hpp>
#include <gmock/gmock.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <map>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>

namespace fs = std::filesystem;

using namespace testing;

class NntpServerNameTest : public Test
{
protected:
    void SetUp() override
    {
        const TestInfo *test_info = UnitTest::GetInstance()->current_test_info();
        m_output_dir = fs::path{TRN_TEST_TMP_DIR} / test_info->test_suite_name() / test_info->name();
        std::error_code error;
        fs::remove_all(m_output_dir, error);
        fs::create_directories(m_output_dir, error);
    }

    void TearDown() override
    {
        std::error_code error;
        fs::remove_all(m_output_dir, error);
    }

    std::string file_ref_name(const fs::path &path) const
    {
        return path.string();
    }

    fs::path m_output_dir;
};

TEST_F(NntpServerNameTest, returnsServerName)
{
    EXPECT_EQ("news.example.test", nntp_server_name("news.example.test"));
}

TEST_F(NntpServerNameTest, readsFirstNonCommentServerNameFromFile)
{
    const fs::path server_file = m_output_dir / "server-name";
    std::ofstream{server_file} << "# comment\n"
                               << "\n"
                               << "news.example.test\n"
                               << "ignored.example.test\n";
    const std::string name = file_ref_name(server_file);

    EXPECT_EQ("news.example.test", nntp_server_name(name));
}

TEST_F(NntpServerNameTest, returnsReferenceNameWhenFileIsMissing)
{
    const std::string name = file_ref_name(m_output_dir / "missing-server-name");

    EXPECT_EQ(name, nntp_server_name(name));
}

class NNTPGetStringTest : public Test
{
public:
    ~NNTPGetStringTest() override = default;

protected:
    void SetUp() override
    {
        Test::SetUp();
        g_nntp.gets_clear_buffer();
        m_connection = std::make_shared<StrictMock<MockNNTPConnection>>();
        m_old_abs_first = g_abs_first;
        m_old_last_cached = g_cache.last_cached;
        m_saved_nntp_link = g_nntp.link;
        g_nntp.link.connection = m_connection;
        g_nntp.link.flags = NNTP_NEW_CMD_OK;
        g_nntp.link.capabilities = {};
        g_nntp.link.unsupported_commands.clear();
    }

    void TearDown() override
    {
        Test::TearDown();
        g_nntp.link.connection.reset();
        g_nntp.link = std::move(m_saved_nntp_link);
        g_abs_first = m_old_abs_first;
        g_cache.last_cached = m_old_last_cached;
    }

    std::shared_ptr<StrictMock<MockNNTPConnection>> m_connection;
    boost::system::error_code                       m_ec;
    ArticleNum                                      m_old_abs_first{};
    ArticleNum                                      m_old_last_cached{};
    NNTPLink                                        m_saved_nntp_link;
};

TEST_F(NNTPGetStringTest, retriesEncryptionRequiredCommandAfterStartTls)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, write_line(StrEq("GROUP comp.lang.apl"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("483 encryption required"));
    EXPECT_CALL(*m_connection, write_line(StrEq("STARTTLS"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("382 continue with TLS negotiation"));
    EXPECT_CALL(*m_connection, start_tls(_));
    EXPECT_CALL(*m_connection, write_line(StrEq("CAPABILITIES"), _));
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("101 capabilities follow"))
        .WillOnce(Return("READER"))
        .WillOnce(Return("."));
    EXPECT_CALL(*m_connection, write_line(StrEq("GROUP comp.lang.apl"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("211 1 1 1 comp.lang.apl"));

    ASSERT_EQ(1, g_nntp.command("GROUP comp.lang.apl"));
    EXPECT_EQ(1, g_nntp.check());
    EXPECT_EQ("211 1 1 1 comp.lang.apl", g_nntp.ser_line);
}

class RequiredTlsPolicyTest : public NNTPGetStringTest
{
protected:
    void SetUp() override;
};

void RequiredTlsPolicyTest::SetUp()
{
    NNTPGetStringTest::SetUp();
    g_nntp.link.allow_starttls = false;
    g_nntp.link.require_tls_for_auth = true;
    g_nntp.link.require_tls_for_posting = true;
}

class CleartextTlsCommandTest : public RequiredTlsPolicyTest, public WithParamInterface<const char *>
{
};

class ImplicitTlsPolicyTest : public RequiredTlsPolicyTest
{
protected:
    void SetUp() override;
};

void ImplicitTlsPolicyTest::SetUp()
{
    RequiredTlsPolicyTest::SetUp();
    g_nntp.link.security = NntpSecurity::IMPLICIT_TLS;
}

class ImplicitTlsCommandTest : public ImplicitTlsPolicyTest, public WithParamInterface<const char *>
{
};

using TlsHelper = std::pair<const char *, int (*)()>;

class ImplicitTlsHelperTest : public ImplicitTlsPolicyTest, public WithParamInterface<TlsHelper>
{
};

TEST_P(CleartextTlsCommandTest, blocksTheCommandBeforeWriting)
{
    EXPECT_CALL(*m_connection, write_line(_, _)).Times(0);

    const int result = g_nntp.command(GetParam());

    EXPECT_LT(result, 0);
}

INSTANTIATE_TEST_SUITE_P(AuthAndPosting, CleartextTlsCommandTest,
                         Values("AUTHINFO USER reader", "AUTHINFO PASS secret", "post"));

TEST_F(NNTPGetStringTest, restoresSelectedGroupAndArticleAfterStartTls)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, write_line(StrEq("GROUP comp.lang.apl"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("211 2 1 2 comp.lang.apl"));
    EXPECT_CALL(*m_connection, write_line(StrEq("STAT 2"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("223 2 <two@example.test>"));
    EXPECT_CALL(*m_connection, write_line(StrEq("BODY"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("483 encryption required"));
    EXPECT_CALL(*m_connection, write_line(StrEq("STARTTLS"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("382 continue with TLS negotiation"));
    EXPECT_CALL(*m_connection, start_tls(_));
    EXPECT_CALL(*m_connection, write_line(StrEq("CAPABILITIES"), _));
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("101 capabilities follow"))
        .WillOnce(Return("READER"))
        .WillOnce(Return("."));
    EXPECT_CALL(*m_connection, write_line(StrEq("GROUP comp.lang.apl"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("211 2 1 2 comp.lang.apl"));
    EXPECT_CALL(*m_connection, write_line(StrEq("STAT 2"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("223 2 <two@example.test>"));
    EXPECT_CALL(*m_connection, write_line(StrEq("BODY"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("222 2 <two@example.test>"));

    ASSERT_EQ(1, g_nntp.command("GROUP comp.lang.apl"));
    ASSERT_EQ(1, g_nntp.check());
    ASSERT_EQ(1, g_nntp.command("STAT 2"));
    ASSERT_EQ(1, g_nntp.check());
    ASSERT_EQ(1, g_nntp.command("BODY"));
    EXPECT_EQ(1, g_nntp.check());
    EXPECT_EQ(222, nntp_response_code(g_nntp.ser_line));
}

TEST_F(NNTPGetStringTest, protectsPostingWithStartTlsBeforeSendingPost)
{
    g_nntp.link.require_tls_for_posting = true;
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add("STARTTLS");
    InSequence sequence;
    EXPECT_CALL(*m_connection, write_line(StrEq("STARTTLS"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("382 continue with TLS negotiation"));
    EXPECT_CALL(*m_connection, start_tls(_));
    EXPECT_CALL(*m_connection, write_line(StrEq("CAPABILITIES"), _));
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("101 capabilities follow"))
        .WillOnce(Return("POST"))
        .WillOnce(Return("."));
    EXPECT_CALL(*m_connection, write_line(StrEq("POST"), _));

    EXPECT_EQ(1, g_nntp.command("POST"));
    EXPECT_EQ(NntpSecurity::START_TLS, g_nntp.link.security);
}

TEST_F(NNTPGetStringTest, authTlsPolicyBlocksPasswordExchangeOnChallenge)
{
    DataSource source;
    source.m_auth_user = "reader";
    source.m_auth_pass = "secret";
    DataSource *const saved_source = g_data_source;
    g_data_source = &source;
    g_nntp.link.allow_starttls = false;
    g_nntp.link.require_tls_for_auth = true;
    EXPECT_CALL(*m_connection, write_line(StrEq("GROUP comp.lang.apl"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("480 authentication required"));

    const int sent = g_nntp.command("GROUP comp.lang.apl");
    const int result = g_nntp.check();
    g_data_source = saved_source;

    EXPECT_EQ(1, sent);
    EXPECT_LT(result, 0);
    EXPECT_EQ(483, nntp_response_code(g_nntp.ser_line));
}

TEST_P(ImplicitTlsCommandTest, sendsTheCommandThroughImplicitTls)
{
    EXPECT_CALL(*m_connection, write_line(StrEq(GetParam()), _));

    const int result = g_nntp.command(GetParam());

    EXPECT_EQ(1, result);
}

INSTANTIATE_TEST_SUITE_P(AuthAndPosting, ImplicitTlsCommandTest,
                         Values("AUTHINFO USER reader", "AUTHINFO PASS secret", "POST"));

TEST_P(ImplicitTlsHelperTest, acceptsExistingImplicitTlsWithoutWriting)
{
    EXPECT_CALL(*m_connection, write_line(_, _)).Times(0);

    const int result = GetParam().second();

    EXPECT_EQ(1, result);
}

INSTANTIATE_TEST_SUITE_P(RequireAndStartTls, ImplicitTlsHelperTest,
                         Values(TlsHelper{"require TLS", nntp_require_tls}, TlsHelper{"start TLS", nntp_start_tls}));

struct NntpCommandCase
{
    const char *modern;
    const char *legacy;
    const char *capability;
    const char *response;
    const char *legacy_response;
    int (*request)();
};

class NntpCommandTest : public NNTPGetStringTest, public WithParamInterface<NntpCommandCase>
{
protected:
    void expect_status(std::string_view command, const char *response)
    {
        EXPECT_CALL(*m_connection, write_line(StrEq(std::string{command}), _));
        EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return(std::string{response}));
    }

    void expect_list(std::string_view command)
    {
        expect_status(command, command == GetParam().legacy ? GetParam().legacy_response : GetParam().response);
        EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("."));
    }
};

TEST_P(NntpCommandTest, prefersAdvertisedModernCommand)
{
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add(GetParam().capability);
    InSequence sequence;
    expect_list(GetParam().modern);

    EXPECT_EQ(1, GetParam().request());
    EXPECT_FALSE(g_nntp.link.flags & NNTP_NEW_CMD_OK);
    nntp_finish_list();
    EXPECT_TRUE(g_nntp.link.flags & NNTP_NEW_CMD_OK);
}

TEST_P(NntpCommandTest, cachesModernRejectionAndUsesLegacyCommand)
{
    InSequence sequence;
    expect_status(GetParam().modern, "500 unknown command");
    expect_list(GetParam().legacy);
    expect_list(GetParam().legacy);

    EXPECT_EQ(1, GetParam().request());
    nntp_finish_list();
    EXPECT_EQ(1, GetParam().request());
    nntp_finish_list();
}

TEST_P(NntpCommandTest, fallsBackWhenAdvertisedModernCommandIsRejected)
{
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add(GetParam().capability);
    InSequence sequence;
    expect_status(GetParam().modern, "500 unknown command");
    expect_list(GetParam().legacy);
    expect_list(GetParam().legacy);

    EXPECT_EQ(1, GetParam().request());
    nntp_finish_list();
    EXPECT_EQ(1, GetParam().request());
    nntp_finish_list();
}

TEST_P(NntpCommandTest, cachesRejectionOfBothCommands)
{
    InSequence sequence;
    expect_status(GetParam().modern, "500 unknown command");
    expect_status(GetParam().legacy, "500 unknown command");

    EXPECT_EQ(-1, GetParam().request());
    EXPECT_EQ(-1, GetParam().request());
}

TEST_P(NntpCommandTest, doesNotProbeUnadvertisedCommands)
{
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add("VERSION 2");

    EXPECT_EQ(-1, GetParam().request());
    EXPECT_EQ(-1, GetParam().request());
}

TEST_P(NntpCommandTest, usesAdvertisedLegacyExtension)
{
    g_nntp.link.capabilities.available = true;
    const std::string_view command{GetParam().legacy};
    g_nntp.link.capabilities.add(command.substr(0, command.find(' ')));
    InSequence sequence;
    expect_list(GetParam().legacy);

    EXPECT_EQ(1, GetParam().request());
    nntp_finish_list();
}

TEST_P(NntpCommandTest, doesNotCacheTemporaryErrorsOrFallBack)
{
    InSequence sequence;
    expect_status(GetParam().modern, "403 temporary failure");
    expect_list(GetParam().modern);

    EXPECT_EQ(0, GetParam().request());
    EXPECT_EQ(1, GetParam().request());
    nntp_finish_list();
}

TEST_P(NntpCommandTest, refreshClearsRejectedCommandState)
{
    InSequence sequence;
    expect_status(GetParam().modern, "500 unknown command");
    expect_status(GetParam().legacy, "500 unknown command");
    expect_status("CAPABILITIES", "101 capabilities follow");
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("VERSION 2"));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return(std::string{GetParam().capability}));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("."));
    expect_list(GetParam().modern);

    EXPECT_EQ(-1, GetParam().request());
    EXPECT_EQ(1, nntp_refresh_capabilities());
    EXPECT_EQ(1, GetParam().request());
    nntp_finish_list();
}

TEST_P(NntpCommandTest, closeClearsRejectedCommandState)
{
    InSequence sequence;
    expect_status(GetParam().modern, "500 unknown command");
    expect_status(GetParam().legacy, "500 unknown command");
    expect_list(GetParam().modern);

    EXPECT_EQ(-1, GetParam().request());
    g_nntp.close(false);
    g_nntp.link.connection = m_connection;
    EXPECT_EQ(1, GetParam().request());
    nntp_finish_list();
}

INSTANTIATE_TEST_SUITE_P(
    ModernCommands, NntpCommandTest,
    Values(NntpCommandCase{"OVER 1-5", "XOVER 1-5", "OVER", "224 overview follows", "224 overview follows",
                           [] { return nntp_overview("1-5"); }},
           NntpCommandCase{"HDR subject 1-5", "XHDR subject 1-5", "HDR", "225 headers follow", "221 headers follow",
                           [] { return nntp_header_values("subject", "1-5"); }},
           NntpCommandCase{"LIST NEWSGROUPS comp.lang.apl", "XGTITLE comp.lang.apl", "LIST ACTIVE NEWSGROUPS",
                           "215 descriptions follow", "282 descriptions follow",
                           [] { return nntp_group_description("comp.lang.apl"); }}),
    [](const TestParamInfo<NntpCommandCase> &info)
    {
        return std::string{info.index == 0 ? "Overview" : info.index == 1 ? "Headers" : "Descriptions"};
    });

TEST_F(NNTPGetStringTest, listVariantRejectionIsCached)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, write_line(StrEq("LIST NEWSGROUPS comp.lang.apl"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("501 unknown LIST variant"));
    EXPECT_CALL(*m_connection, write_line(StrEq("XGTITLE comp.lang.apl"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("282 descriptions follow"));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("."));
    EXPECT_CALL(*m_connection, write_line(StrEq("XGTITLE comp.lang.c++"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("282 descriptions follow"));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("."));

    EXPECT_EQ(1, nntp_group_description("comp.lang.apl"));
    nntp_finish_list();
    EXPECT_EQ(1, nntp_group_description("comp.lang.c++"));
    nntp_finish_list();
}

TEST_F(NNTPGetStringTest, overviewSyntaxErrorDoesNotDisableCommand)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, write_line(StrEq("OVER 1-5"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("501 invalid range"));
    EXPECT_CALL(*m_connection, write_line(StrEq("OVER 1-6"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("224 overview follows"));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("."));

    EXPECT_EQ(-1, nntp_overview("1-5"));
    EXPECT_EQ(1, nntp_overview("1-6"));
    nntp_finish_list();
}

class RejectedNntpCommandTest : public NNTPGetStringTest
{
protected:
    void expect_rejected(std::initializer_list<const char *> commands);
};

void RejectedNntpCommandTest::expect_rejected(std::initializer_list<const char *> commands)
{
    InSequence sequence;
    for (const char *command : commands)
    {
        EXPECT_CALL(*m_connection, write_line(StrEq(command), _));
        EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("500 unknown command"));
    }
}

TEST_F(RejectedNntpCommandTest, cachesOverviewRejection)
{
    expect_rejected({"OVER 1-5", "XOVER 1-5"});
    ASSERT_EQ(-1, nntp_overview("1-5"));

    const int result = nntp_overview("6-10");

    EXPECT_EQ(-1, result);
}

TEST_F(RejectedNntpCommandTest, cachesHeaderRejection)
{
    expect_rejected({"HDR subject 1-5", "XHDR subject 1-5"});
    ASSERT_EQ(-1, nntp_header_values("subject", "1-5"));

    const int result = nntp_header_values("from", "6-10");

    EXPECT_EQ(-1, result);
}

TEST_F(RejectedNntpCommandTest, cachesGroupDescriptionRejection)
{
    expect_rejected({"LIST NEWSGROUPS comp.lang.apl", "XGTITLE comp.lang.apl"});
    ASSERT_EQ(-1, nntp_group_description("comp.lang.apl"));

    const int result = nntp_group_description("comp.lang.c++");

    EXPECT_EQ(-1, result);
}

TEST_F(RejectedNntpCommandTest, rejectionDoesNotSuppressOtherCommandFamilies)
{
    expect_rejected({"OVER 1-5", "XOVER 1-5", "HDR subject 1-5", "XHDR subject 1-5", "LIST NEWSGROUPS comp.lang.apl",
                     "XGTITLE comp.lang.apl"});

    const int overview = nntp_overview("1-5");
    const int header = nntp_header_values("subject", "1-5");
    const int description = nntp_group_description("comp.lang.apl");

    EXPECT_EQ(-1, overview);
    EXPECT_EQ(-1, header);
    EXPECT_EQ(-1, description);
}

TEST_F(NNTPGetStringTest, overviewFormatRejectionIsCached)
{
    EXPECT_CALL(*m_connection, write_line(StrEq("LIST OVERVIEW.FMT"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("501 unknown LIST variant"));

    EXPECT_EQ(-1, nntp_overview_format());
    EXPECT_EQ(-1, nntp_overview_format());
}

TEST_F(NNTPGetStringTest, capabilitiesConsumeCompleteListBeforeNextCommand)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, write_line(StrEq("CAPABILITIES"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("101 capabilities follow\r\n"));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("VERSION 2\r\n"));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("LIST ACTIVE NEWSGROUPS\r\n"));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("OVER MSGID\r\n"));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return(".\r\n"));
    EXPECT_CALL(*m_connection, write_line(StrEq("DATE"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("111 20261019010000\r\n"));

    EXPECT_EQ(1, nntp_refresh_capabilities());
    EXPECT_TRUE(g_nntp.link.capabilities.available);
    EXPECT_TRUE(g_nntp.link.capabilities.has("VERSION", "2"));
    EXPECT_TRUE(g_nntp.link.capabilities.has("LIST", "ACTIVE"));
    EXPECT_TRUE(g_nntp.link.capabilities.has("OVER", "MSGID"));
    EXPECT_FALSE(g_nntp.link.capabilities.has("HDR"));
    EXPECT_TRUE(g_nntp.link.flags & NNTP_NEW_CMD_OK);
    EXPECT_EQ(1, g_nntp.command("DATE"));
    EXPECT_EQ(1, g_nntp.check());
    EXPECT_EQ("111 20261019010000", g_nntp.ser_line);
}

TEST_F(NNTPGetStringTest, emptyCapabilityListIsAvailable)
{
    EXPECT_CALL(*m_connection, write_line(StrEq("CAPABILITIES"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("101 capabilities follow")).WillOnce(Return("."));

    EXPECT_EQ(1, nntp_refresh_capabilities());
    EXPECT_TRUE(g_nntp.link.capabilities.available);
    EXPECT_FALSE(g_nntp.link.capabilities.has("READER"));
}

TEST_F(NNTPGetStringTest, unsupportedCapabilitiesClearPreviousList)
{
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add("STARTTLS");
    EXPECT_CALL(*m_connection, write_line(StrEq("CAPABILITIES"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("500 unknown command"));

    EXPECT_EQ(0, nntp_refresh_capabilities());
    EXPECT_FALSE(g_nntp.link.capabilities.available);
    EXPECT_FALSE(g_nntp.link.capabilities.has("STARTTLS"));
    EXPECT_TRUE(g_nntp.link.flags & NNTP_NEW_CMD_OK);
}

TEST_F(NNTPGetStringTest, truncatedCapabilitiesDiscardPartialListAndConnection)
{
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add("STARTTLS");
    EXPECT_CALL(*m_connection, write_line(StrEq("CAPABILITIES"), _));
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("101 capabilities follow"))
        .WillOnce(Return("READER"))
        .WillOnce(Invoke(
            [](error_code_t &ec)
            {
                ec = boost::asio::error::eof;
                return std::string{};
            }));

    EXPECT_EQ(-1, nntp_refresh_capabilities());
    EXPECT_FALSE(g_nntp.link.capabilities.available);
    EXPECT_FALSE(g_nntp.link.capabilities.has("STARTTLS"));
    EXPECT_FALSE(g_nntp.link.capabilities.has("READER"));
    EXPECT_FALSE(g_nntp.link.connection);
    EXPECT_TRUE(g_nntp.link.flags & NNTP_NEW_CMD_OK);
}

TEST_F(NNTPGetStringTest, closeDiscardsCapabilities)
{
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add("READER");

    g_nntp.close(false);

    EXPECT_FALSE(g_nntp.link.capabilities.available);
    EXPECT_FALSE(g_nntp.link.capabilities.has("READER"));
}

TEST_F(NNTPGetStringTest, getALineReturnsServerLine)
{
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(DoAll(SetArgReferee<0>(m_ec), Return("server line")));

    const std::string line = nntp_get_a_line();

    EXPECT_EQ("server line", line);
}

class NNTPTransportFailureTest : public NNTPGetStringTest, public WithParamInterface<error_code_t>
{
};

TEST_P(NNTPTransportFailureTest, checkReportsAReadFailureAsServerLoss)
{
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(DoAll(SetArgReferee<0>(GetParam()), Return("")));

    const int result = g_nntp.check();

    EXPECT_EQ(-2, result);
    EXPECT_EQ("503 Server closed connection.", g_nntp.ser_line);
}

INSTANTIATE_TEST_SUITE_P(TransportError, NNTPTransportFailureTest,
                         Values(error_code_t{boost::asio::error::connection_reset},
                                error_code_t{boost::asio::error::eof}));

TEST_F(NNTPGetStringTest, checkKeepsAServerErrorDistinctFromTransportLoss)
{
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("503 Server cannot perform this command."));

    const int result = g_nntp.check();

    EXPECT_EQ(-1, result);
    EXPECT_EQ("503 Server cannot perform this command.", g_nntp.ser_line);
}

TEST_F(NNTPGetStringTest, checkStoresStatusLineWithoutCrlf)
{
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 ready\r\n"));

    EXPECT_EQ(1, g_nntp.check());

    EXPECT_EQ("200 ready", g_nntp.ser_line);
}

TEST_F(NNTPGetStringTest, checkStoresFullStatusLine)
{
    const std::string detail(static_cast<std::size_t>(NNTP_STRLEN) + 8, 'x');
    const std::string status_line{"200 " + detail};
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return(status_line));

    EXPECT_EQ(1, g_nntp.check());

    EXPECT_EQ(status_line, g_nntp.ser_line);
}

TEST_F(NNTPGetStringTest, string_line_fits)
{
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(DoAll(SetArgReferee<0>(m_ec), Return("this fits")));
    std::string line{"junk"};

    const NNTPGetsResult result = g_nntp.gets(line, 1024);

    EXPECT_EQ(NGSR_FULL_LINE, result);
    EXPECT_EQ("this fits", line);
}

TEST_F(NNTPGetStringTest, string_line_strips_crlf)
{
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(DoAll(SetArgReferee<0>(m_ec), Return("this fits\r\n")));
    std::string line{"junk"};

    const NNTPGetsResult result = g_nntp.gets(line, 1024);

    EXPECT_EQ(NGSR_FULL_LINE, result);
    EXPECT_EQ("this fits", line);
}

TEST_F(NNTPGetStringTest, string_partial_line_continues_from_saved_text)
{
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(DoAll(SetArgReferee<0>(m_ec), Return("this does not fit")));
    std::string line;

    EXPECT_EQ(NGSR_PARTIAL_LINE, g_nntp.gets(line, 5));
    EXPECT_EQ("this", line);
    EXPECT_EQ(NGSR_PARTIAL_LINE, g_nntp.gets(line, 5));
    EXPECT_EQ(" doe", line);
    EXPECT_EQ(NGSR_PARTIAL_LINE, g_nntp.gets(line, 5));
    EXPECT_EQ("s no", line);
    EXPECT_EQ(NGSR_FULL_LINE, g_nntp.gets(line, 5));
    EXPECT_EQ("t fit", line);
}

TEST_F(NNTPGetStringTest, returnsALineAtTheExactLimitAsComplete)
{
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("12345"));
    std::string line;

    const NNTPGetsResult result = g_nntp.gets(line, 5);

    EXPECT_EQ(NGSR_FULL_LINE, result);
    EXPECT_EQ("12345", line);
}

TEST_F(NNTPGetStringTest, string_error_leaves_line_unchanged)
{
    m_ec = boost::asio::error::eof;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(DoAll(SetArgReferee<0>(m_ec), Return("this does not fit")));
    std::string line{"junk"};

    const NNTPGetsResult result = g_nntp.gets(line, 1024);

    EXPECT_EQ(NGSR_ERROR, result);
    EXPECT_EQ("junk", line);
}

TEST_F(NNTPGetStringTest, finishListDrainsUntilTerminator)
{
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("comp.lang.apl 2 1 y"))
        .WillOnce(Return("comp.lang.c++ 2 1 y"))
        .WillOnce(Return("."));

    nntp_finish_list();
}

TEST_F(NNTPGetStringTest, finishListDrainsLongLinesUntilTerminator)
{
    const std::string long_line(static_cast<std::size_t>(NNTP_STRLEN) + 8, 'x');
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return(long_line)).WillOnce(Return("."));

    nntp_finish_list();
}

TEST_F(NNTPGetStringTest, finishListStopsOnReadError)
{
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("comp.lang.apl 2 1 y"))
        .WillOnce(Invoke(
            [](error_code_t &ec)
            {
                ec = boost::asio::error::eof;
                return "ignored";
            }));

    nntp_finish_list();
}

TEST_F(NNTPGetStringTest, statFormatsArticleNumberCommand)
{
    EXPECT_CALL(*m_connection, write_line(StrEq("STAT 123"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("223 123 <message@example.test>"));

    EXPECT_EQ(1, nntp_stat(ArticleNum{123}));
}

TEST_F(NNTPGetStringTest, statIdParsesArticleNumber)
{
    EXPECT_CALL(*m_connection, write_line(StrEq("STAT <message@example.test>"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("223 123 <message@example.test>"));

    EXPECT_EQ(ArticleNum{123}, nntp_stat_id("<message@example.test>"));
}

TEST_F(NNTPGetStringTest, statIdReturnsZeroForMalformedArticleNumber)
{
    EXPECT_CALL(*m_connection, write_line(StrEq("STAT <message@example.test>"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("223 <message@example.test>"));

    EXPECT_EQ(ArticleNum{}, nntp_stat_id("<message@example.test>"));
}

TEST_F(NNTPGetStringTest, findRealArticleParsesNextArticleNumber)
{
    InSequence sequence;
    g_abs_first = ArticleNum{1};
    g_cache.last_cached = ArticleNum{100};
    EXPECT_CALL(*m_connection, write_line(StrEq("STAT 100"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("223 100 <cached@example.test>"));
    EXPECT_CALL(*m_connection, write_line(StrEq("NEXT"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("223 123 <next@example.test>"));

    EXPECT_EQ(ArticleNum{123}, nntp_find_real_art(ArticleNum{100}));
}

TEST_F(NNTPGetStringTest, findRealArticleReturnsZeroForMalformedNextArticleNumber)
{
    InSequence sequence;
    g_abs_first = ArticleNum{1};
    g_cache.last_cached = ArticleNum{100};
    EXPECT_CALL(*m_connection, write_line(StrEq("STAT 100"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("223 100 <cached@example.test>"));
    EXPECT_CALL(*m_connection, write_line(StrEq("NEXT"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("223 <next@example.test>"));

    EXPECT_EQ(ArticleNum{}, nntp_find_real_art(ArticleNum{100}));
}

TEST_F(NNTPGetStringTest, headerFormatsArticleNumberCommand)
{
    EXPECT_CALL(*m_connection, write_line(StrEq("HEAD 123"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("221 123 <message@example.test> header follows"));

    EXPECT_EQ(1, nntp_header(ArticleNum{123}));
}

TEST_F(NNTPGetStringTest, groupParsesArticleRange)
{
    NewsgroupData group{};
    EXPECT_CALL(*m_connection, write_line(StrEq("GROUP comp.lang.apl"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("211 3 10 12 comp.lang.apl"));

    EXPECT_EQ(1, nntp_group("comp.lang.apl", &group));
    EXPECT_EQ(ArticleNum{10}, group.m_abs_first);
    EXPECT_EQ(ArticleNum{12}, group.m_ng_max);
}

TEST_F(NNTPGetStringTest, groupEmptyUsesArticleAfterPreviousMaximum)
{
    NewsgroupData group{};
    group.m_ng_max = ArticleNum{123};
    EXPECT_CALL(*m_connection, write_line(StrEq("GROUP comp.empty"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("211 0 0 0 comp.empty"));

    EXPECT_EQ(1, nntp_group("comp.empty", &group));
    EXPECT_EQ(ArticleNum{124}, group.m_abs_first);
    EXPECT_EQ(ArticleNum{123}, group.m_ng_max);
}

TEST_F(NNTPGetStringTest, newGroupsFormatsGmtTimestampCommand)
{
    EXPECT_CALL(*m_connection, write_line(StrEq("NEWGROUPS 700101 000000 GMT"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("231 list of new newsgroups follows"));

    EXPECT_EQ(1, nntp_new_groups(std::time_t{}));
}

class NNTPBodyTest : public NNTPGetStringTest
{
protected:
    void SetUp() override
    {
        NNTPGetStringTest::SetUp();
        head_init();

        m_old_art_fp = g_art_input.fp;
        m_old_current_path = fs::current_path();
        m_old_parsed_art = g_parsed_header.parsed_art;
        m_old_nntp_flags = g_nntp.link.flags;
        m_old_pid = g_our_pid;

        const TestInfo *test_info = UnitTest::GetInstance()->current_test_info();
        m_output_dir = fs::path{TRN_TEST_TMP_DIR} / test_info->test_suite_name() / test_info->name();

        std::error_code error;
        fs::remove_all(m_output_dir, error);
        ASSERT_FALSE(error) << error.message();
        fs::create_directories(m_output_dir, error);
        ASSERT_FALSE(error) << error.message();
        fs::current_path(m_output_dir, error);
        ASSERT_FALSE(error) << error.message();

        (void) g_nntp_art.art_name(ArticleNum{}, false);
        g_art_input.fp = nullptr;
        g_parsed_header.parsed_art = ArticleNum{};
        g_nntp.link.flags = NNTP_NEW_CMD_OK;
        g_our_pid = 24680;
    }

    void TearDown() override
    {
        if (g_art_input.fp != nullptr)
        {
            std::fclose(g_art_input.fp);
            g_art_input.fp = nullptr;
        }
        (void) g_nntp_art.art_name(ArticleNum{}, false);

        g_art_input.fp = m_old_art_fp;
        g_parsed_header.parsed_art = m_old_parsed_art;
        g_nntp.link.flags = m_old_nntp_flags;
        g_our_pid = m_old_pid;
        head_final();

        std::error_code error;
        fs::current_path(m_old_current_path, error);
        fs::remove_all(m_output_dir, error);

        NNTPGetStringTest::TearDown();
    }

    std::FILE *m_old_art_fp{};
    fs::path   m_old_current_path;
    ArticleNum m_old_parsed_art{};
    NNTPFlags  m_old_nntp_flags{};
    long       m_old_pid{};
    fs::path   m_output_dir;
};

TEST_F(NNTPBodyTest, unstuffsDotPrefixedBodyLines)
{
    EXPECT_CALL(*m_connection, write_line(StrEq("ARTICLE 7"), _));
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("220 7 <message@example.test> article follows"))
        .WillOnce(Return("plain"))
        .WillOnce(Return("..dot-stuffed"))
        .WillOnce(Return("."));

    g_nntp_art.body(ArticleNum{7});

    EXPECT_EQ("plain\n", g_nntp_art.read_art(NNTP_STRLEN));
    EXPECT_EQ(".dot-stuffed\n", g_nntp_art.read_art(NNTP_STRLEN));
    EXPECT_TRUE(g_nntp_art.read_art(NNTP_STRLEN).empty());
}

TEST_F(NNTPBodyTest, preservesYencBytesWhenRereadingCachedArticle)
{
    std::vector<std::string> lines{"220 7 <message@example.test> article follows", "Subject: binary", ""};
    std::string_view         text = YENC_ALL_BYTES;
    while (!text.empty())
    {
        const std::size_t end = text.find('\n');
        lines.emplace_back(text.substr(0, end));
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    }
    lines.emplace_back(".");
    EXPECT_CALL(*m_connection, write_line(StrEq("ARTICLE 7"), _));
    testing::internal::TypedExpectation<std::string(error_code_t &)> &reads = EXPECT_CALL(*m_connection, read_line(_));
    for (const std::string &line : lines)
    {
        reads.WillOnce(Return(line));
    }
    g_nntp_art.body(ArticleNum{7});
    for (int pass = 0; pass < 2; ++pass)
    {
        SCOPED_TRACE(pass);
        std::string article;
        for (std::string chunk = g_nntp_art.read_art(NNTP_STRLEN); !chunk.empty();
             chunk = g_nntp_art.read_art(NNTP_STRLEN))
        {
            article += chunk;
        }
        const std::optional<YencPart> decoded = yenc_decode(article);
        ASSERT_TRUE(decoded);
        ASSERT_EQ(256U, decoded->data.size());
        for (int i = 0; i < 256; ++i)
        {
            EXPECT_EQ(i, static_cast<unsigned char>(decoded->data[i]));
        }
        ASSERT_EQ(0, g_nntp_art.seek_art(ArticlePosition{}));
    }
}

TEST_F(NNTPBodyTest, stopsBodyReadOnReadError)
{
    EXPECT_CALL(*m_connection, write_line(StrEq("ARTICLE 7"), _));
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("220 7 <message@example.test> article follows"))
        .WillOnce(Invoke(
            [](error_code_t &ec)
            {
                ec = boost::asio::error::eof;
                return "ignored";
            }));

    g_nntp_art.body(ArticleNum{7});

    EXPECT_TRUE(g_nntp_art.read_art(NNTP_STRLEN).empty());
}

TEST_F(NNTPBodyTest, requestsBodyWhenArticleHeaderIsParsed)
{
    const std::string header{"Subject: cached\n\n"};
    g_parsed_header.head_buf = header;
    g_parsed_header.parsed_art = ArticleNum{7};

    EXPECT_CALL(*m_connection, write_line(StrEq("BODY 7"), _));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("222 7 <message@example.test> body follows"));

    g_nntp_art.body(ArticleNum{7});
}

class RemoteHeaderPrefetchTest : public NNTPGetStringTest
{
protected:
    void SetUp() override
    {
        NNTPGetStringTest::SetUp();

        m_old_data_source = g_data_source;
        m_old_article_list = std::move(g_cache.article_list);
        m_old_parsed_art = g_parsed_header.parsed_art;
        m_old_last_art = g_last_art;
        m_old_nntp_flags = g_nntp.link.flags;

        g_data_source = &m_data_source;
        m_data_source.m_flags = DF_REMOTE;
        g_cache.article_list.clear();
        g_cache.ptr(ArticleNum{1})->m_flags = AF_EXISTS;
        g_parsed_header.parsed_art = ArticleNum{};
        g_last_art = ArticleNum{1};
        g_nntp.link.flags = NNTP_NEW_CMD_OK;
    }

    void TearDown() override
    {
        g_nntp.link.flags = m_old_nntp_flags;
        g_last_art = m_old_last_art;
        g_parsed_header.parsed_art = m_old_parsed_art;
        g_cache.article_list.clear();
        g_cache.article_list = std::move(m_old_article_list);
        g_data_source = m_old_data_source;

        NNTPGetStringTest::TearDown();
    }

    DataSource                    m_data_source{};
    DataSource                   *m_old_data_source{};
    std::map<ArticleNum, Article> m_old_article_list;
    ArticleNum                    m_old_parsed_art{};
    ArticleNum                    m_old_last_art{};
    NNTPFlags                     m_old_nntp_flags{};
};

TEST_F(RemoteHeaderPrefetchTest, readsHeaderLineFromXhdr)
{
    EXPECT_CALL(*m_connection, write_line(StrEq("HDR from 1-1"), _));
    EXPECT_CALL(*m_connection, write_line(StrEq("XHDR from 1-1"), _));
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("500 unknown command"))
        .WillOnce(Return("221 Header follows"))
        .WillOnce(Return("1 Casey <casey@example.test>\r"))
        .WillOnce(Return("."));

    const std::string from = prefetch_lines_copy(ArticleNum{1}, FROM_LINE);

    EXPECT_EQ("Casey <casey@example.test>", from);
    EXPECT_EQ("Casey <casey@example.test>", g_cache.ptr(ArticleNum{1})->get_cached_line_text(FROM_LINE, false));
}

TEST_F(RemoteHeaderPrefetchTest, readsHdrWithConfiguredBrokenXhdrPolicy)
{
    m_data_source.m_flags |= DF_XHDR_BROKEN;
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add("HDR");
    EXPECT_CALL(*m_connection, write_line(StrEq("HDR from 1-1"), _));
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("225 headers follow"))
        .WillOnce(Return("1 Casey <casey@example.test>\r\n"))
        .WillOnce(Return("."));

    EXPECT_EQ("Casey <casey@example.test>", prefetch_lines_copy(ArticleNum{1}, FROM_LINE));
}

TEST_F(RemoteHeaderPrefetchTest, readsUncachedHeaderFromHdr)
{
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add("HDR");
    EXPECT_CALL(*m_connection, write_line(StrEq("HDR keywords 1"), _));
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("225 headers follow"))
        .WillOnce(Return("1 array programming\r\n"))
        .WillOnce(Return("."));

    EXPECT_EQ("array programming", prefetch_lines_copy(ArticleNum{1}, KEYW_LINE));
}

TEST_F(RemoteHeaderPrefetchTest, hdrEmptyValueDoesNotMarkArticleMissing)
{
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add("HDR");
    g_last_art = ArticleNum{2};
    g_cache.ptr(ArticleNum{2})->m_flags = AF_EXISTS;
    EXPECT_CALL(*m_connection, write_line(StrEq("HDR from 1-2"), _));
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("225 headers follow"))
        .WillOnce(Return("1\r\n"))
        .WillOnce(Return("2 Casey <casey@example.test>\r\n"))
        .WillOnce(Return("."));

    EXPECT_TRUE(prefetch_lines_copy(ArticleNum{1}, FROM_LINE).empty());
    EXPECT_TRUE(g_cache.ptr(ArticleNum{1})->m_flags & AF_EXISTS);
    EXPECT_EQ("Casey <casey@example.test>", g_cache.ptr(ArticleNum{2})->get_cached_line_text(FROM_LINE, false));
}

TEST_F(RemoteHeaderPrefetchTest, leavesUnreadHeaderRecordsPendingAfterDisconnect)
{
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add("HDR");
    g_last_art = ArticleNum{3};
    g_cache.ptr(ArticleNum{2})->m_flags = AF_EXISTS;
    EXPECT_CALL(*m_connection, write_line(StrEq("HDR from 1-3"), _));
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("225 headers follow"))
        .WillOnce(Return("1 Casey <casey@example.test>\r\n"))
        .WillOnce(DoAll(SetArgReferee<0>(error_code_t{boost::asio::error::eof}), Return(std::string{})));

    const std::string from = prefetch_lines_copy(ArticleNum{1}, FROM_LINE);

    EXPECT_EQ("Casey <casey@example.test>", from);
    EXPECT_TRUE(g_cache.ptr(ArticleNum{2})->m_flags & AF_EXISTS);
}
