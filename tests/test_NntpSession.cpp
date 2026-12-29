// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <nntp/NntpSession.h>
//
#include <support/MockNNTPConnection.h>
#include <support/MockNntpServer.h>
#include <support/NntpTestCertificate.h>
#include <tests/test_config.h>

#include <config/common.h>
#include <nntp/nntpauth.h>
#include <nntp/nntpclient.h>
#include <nntp/nntpinit.h>
#include <trn/Article.h>
#include <trn/datasrc.h>
#include <trn/nntp.h>

#include <boost/asio/error.hpp>
#include <gmock/gmock.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;

using namespace testing;

using MockNNTPConnectionFactory =
    StrictMock<MockFunction<ConnectionPtr(std::string_view machine, int port, std::string_view service)>>;

class NNTPTest : public Test
{
public:
    ~NNTPTest() override = default;

protected:
    void SetUp() override
    {
        init_nntp();
        m_saved_nntp_link = g_nntp.link;
        g_nntp.link = {};
        set_nntp_connection_factory(m_factory.AsStdFunction());
        m_connection = std::make_shared<StrictMock<MockNNTPConnection>>();
    }

    void TearDown() override
    {
        g_nntp.link.connection.reset();
        g_nntp.link = std::move(m_saved_nntp_link);
        g_nntp.gets_clear_buffer();
        init_nntp();
    }

    void configure_factory_create(ConnectionPtr result)
    {
        EXPECT_CALL(m_factory, Call(std::string_view{m_machine}, _, std::string_view{"nntp"}))
            .WillOnce(Return(std::move(result)));
    }

    void expect_reply(std::string_view command, const std::vector<std::string> &lines)
    {
        EXPECT_CALL(*m_connection, write_line(StrEq(std::string{command}), _));
        for (const std::string &line : lines)
        {
            EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return(line));
        }
    }

    NNTPLink                                        m_saved_nntp_link;
    const char *const                               m_machine{"news.gmane.io"};
    MockNNTPConnectionFactory                       m_factory;
    std::shared_ptr<StrictMock<MockNNTPConnection>> m_connection;
};

TEST_F(NNTPTest, server_init_connection_failed)
{
    configure_factory_create(nullptr);
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add("STARTTLS");
    g_nntp.link.unsupported_commands.push_back("OVER");

    const int result = server_init(m_machine);

    EXPECT_EQ(-1, result);
    EXPECT_FALSE(g_nntp.link.capabilities.available);
    EXPECT_FALSE(g_nntp.link.capabilities.has("STARTTLS"));
    EXPECT_TRUE(g_nntp.link.unsupported_commands.empty());
}

TEST_F(NNTPTest, nntpConnectConnectionFailedReportsUnavailable)
{
    configure_factory_create(nullptr);

    testing::internal::CaptureStdout();
    const int         result = nntp_connect(m_machine, false);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(0, result);
    EXPECT_EQ("News server \"news.gmane.io\" is unavailable.\n", output);
}

TEST_F(NNTPTest, connectsImplicitTlsBeforeGreetingAndOnReconnect)
{
    g_nntp.link.implicit_tls = true;
    g_nntp.link.allow_starttls = false;
    InSequence sequence;
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        EXPECT_CALL(m_factory, Call(std::string_view{m_machine}, 563, std::string_view{"nntps"}))
            .WillOnce(Return(m_connection));
        EXPECT_CALL(*m_connection, start_tls(_));
        EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 encrypted server ready"));
        expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "."});
    }

    for (int attempt = 0; attempt < 2; ++attempt)
    {
        EXPECT_EQ(200, server_init(m_machine));
        EXPECT_EQ(NntpSecurity::IMPLICIT_TLS, g_nntp.link.security);
        g_nntp.close(false);
        EXPECT_EQ(NntpSecurity::CLEAR_TEXT, g_nntp.link.security);
        EXPECT_TRUE(g_nntp.link.implicit_tls);
    }
}

TEST_F(NNTPTest, connectsImplicitTlsOnExplicitPortWithoutAnotherUpgrade)
{
    g_nntp.link.implicit_tls = true;
    g_nntp.link.port_number = 5563;
    InSequence sequence;
    EXPECT_CALL(m_factory, Call(std::string_view{m_machine}, 5563, std::string_view{"nntps"}))
        .WillOnce(Return(m_connection));
    EXPECT_CALL(*m_connection, start_tls(_));
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 encrypted server ready"));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "MODE-READER", "STARTTLS", "."});
    expect_reply("MODE READER", {"201 encrypted reader ready"});
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "STARTTLS", "."});

    EXPECT_EQ(201, server_init(m_machine));
    EXPECT_EQ(NntpSecurity::IMPLICIT_TLS, g_nntp.link.security);
}

TEST_F(NNTPTest, closesImplicitTlsWhenHandshakeFailsBeforeGreeting)
{
    g_nntp.link.implicit_tls = true;
    EXPECT_CALL(m_factory, Call(std::string_view{m_machine}, 563, std::string_view{"nntps"}))
        .WillOnce(Return(m_connection));
    EXPECT_CALL(*m_connection, start_tls(_))
        .WillOnce([](error_code_t &ec) { ec = boost::asio::error::connection_reset; });

    EXPECT_EQ(-1, server_init(m_machine));
    EXPECT_FALSE(g_nntp.link.connection);
    EXPECT_EQ(NntpSecurity::CLEAR_TEXT, g_nntp.link.security);
}

class NNTPConnectedTest : public NNTPTest
{
public:
    ~NNTPConnectedTest() override = default;

protected:
    void SetUp() override
    {
        NNTPTest::SetUp();
        configure_factory_create(m_connection);
    }
};

TEST_F(NNTPConnectedTest, upgradesAdvertisedStartTlsBeforeReading)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "STARTTLS", "XOLD", "."});
    expect_reply("STARTTLS", {"382 continue with TLS negotiation"});
    EXPECT_CALL(*m_connection, start_tls(_));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "OVER", "."});

    EXPECT_EQ(NNTP_POSTOK_VAL, server_init(m_machine));
    EXPECT_TRUE(g_nntp.link.capabilities.has("OVER"));
    EXPECT_FALSE(g_nntp.link.capabilities.has("XOLD"));
    EXPECT_FALSE(g_nntp.link.capabilities.has("STARTTLS"));
}

TEST_F(NNTPConnectedTest, closesConnectionWhenStartTlsHandshakeFails)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "STARTTLS", "."});
    expect_reply("STARTTLS", {"382 continue with TLS negotiation"});
    EXPECT_CALL(*m_connection, start_tls(_))
        .WillOnce([](error_code_t &ec) { ec = boost::asio::error::connection_reset; });

    EXPECT_EQ(-1, server_init(m_machine));
    EXPECT_FALSE(g_nntp.link.connection);
    EXPECT_FALSE(g_nntp.link.capabilities.available);
}

TEST_F(NNTPConnectedTest, closesConnectionWhenStartTlsIsUnavailable)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "STARTTLS", "."});
    expect_reply("STARTTLS", {"502 command unavailable"});

    EXPECT_EQ(-1, server_init(m_machine));
    EXPECT_FALSE(g_nntp.link.connection);
}

TEST_F(NNTPConnectedTest, closesConnectionWhenStartTlsCannotNegotiate)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "STARTTLS", "."});
    expect_reply("STARTTLS", {"580 cannot initiate TLS negotiation"});

    EXPECT_EQ(-1, server_init(m_machine));
    EXPECT_FALSE(g_nntp.link.connection);
}

TEST_F(NNTPConnectedTest, defersForcedAuthUntilAfterStartTlsDiscovery)
{
    DataSource source;
    source.m_auth_user = "reader";
    source.m_auth_pass = "secret";
    DataSource *const saved_source = g_data_source;
    g_data_source = &source;
    g_nntp.link.flags = NNTP_NEW_CMD_OK | NNTP_FORCE_AUTH_NOW;
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "STARTTLS", "."});
    expect_reply("STARTTLS", {"382 continue with TLS negotiation"});
    EXPECT_CALL(*m_connection, start_tls(_));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "."});

    const int result = server_init(m_machine);
    g_data_source = saved_source;

    EXPECT_EQ(200, result);
    EXPECT_EQ(NntpSecurity::START_TLS, g_nntp.link.security);
    EXPECT_TRUE(g_nntp.link.flags & NNTP_FORCE_AUTH_NOW);
}

TEST_F(NNTPConnectedTest, handlesAuthChallengeDuringStartTlsDiscovery)
{
    DataSource source;
    source.m_auth_user = "reader";
    source.m_auth_pass = "secret";
    DataSource *const saved_source = g_data_source;
    g_data_source = &source;
    g_nntp.link.flags = NNTP_NEW_CMD_OK | NNTP_FORCE_AUTH_NOW;
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"480 authentication required"});
    expect_reply("AUTHINFO USER reader", {"381 password required"});
    expect_reply("AUTHINFO PASS secret", {"281 authentication accepted"});
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "."});

    const int result = server_init(m_machine);
    g_data_source = saved_source;

    EXPECT_EQ(200, result);
    EXPECT_FALSE(g_nntp.link.flags & NNTP_FORCE_AUTH_NOW);
}

TEST_F(NNTPConnectedTest, server_init_ok)
{
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("200 news.gmane.io InterNetNews NNRP server INN 2.6.3 ready (posting ok)"))
        .WillOnce(Return("500 unknown command"))
        .WillOnce(Return("200 news.gmane.io InterNetNews NNRP server INN 2.6.3 ready (posting ok)"))
        .WillOnce(Return("500 unknown command"));
    EXPECT_CALL(*m_connection, write_line(StrEq("CAPABILITIES"), _)).Times(2);
    EXPECT_CALL(*m_connection, write_line(StrEq("MODE READER"), _)).Times(1);

    const int result = server_init(m_machine);

    EXPECT_EQ(NNTP_POSTOK_VAL, result);
    EXPECT_FALSE(g_nntp.link.capabilities.available);
}

TEST_F(NNTPConnectedTest, server_init_posting_prohibited)
{
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("201 news.gmane.io InterNetNews NNRP server INN 2.6.3 ready (posting prohibited)"))
        .WillOnce(Return("500 unknown command"))
        .WillOnce(Return("201 news.gmane.io InterNetNews NNRP server INN 2.6.3 ready (posting prohibited)"))
        .WillOnce(Return("500 unknown command"));
    EXPECT_CALL(*m_connection, write_line(StrEq("CAPABILITIES"), _)).Times(2);
    EXPECT_CALL(*m_connection, write_line(StrEq("MODE READER"), _)).Times(1);

    const int result = server_init(m_machine);

    EXPECT_EQ(NNTP_NOPOSTOK_VAL, result);
}

TEST_F(NNTPConnectedTest, refreshesCapabilitiesAfterReaderMode)
{
    g_nntp.link.allow_starttls = false;
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "VERSION 2", "MODE-READER", "STARTTLS", "."});
    expect_reply("MODE READER", {"201 reader mode, posting prohibited"});
    expect_reply("CAPABILITIES", {"101 capabilities follow", "VERSION 2", "READER", "OVER MSGID", "HDR", "."});

    EXPECT_EQ(NNTP_NOPOSTOK_VAL, server_init(m_machine));
    EXPECT_EQ("201 reader mode, posting prohibited", g_nntp.ser_line);
    EXPECT_TRUE(g_nntp.link.capabilities.available);
    EXPECT_TRUE(g_nntp.link.capabilities.has("READER"));
    EXPECT_TRUE(g_nntp.link.capabilities.has("OVER", "MSGID"));
    EXPECT_TRUE(g_nntp.link.capabilities.has("HDR"));
    EXPECT_FALSE(g_nntp.link.capabilities.has("MODE-READER"));
    EXPECT_FALSE(g_nntp.link.capabilities.has("STARTTLS"));
    EXPECT_TRUE(g_nntp.link.flags & NNTP_NEW_CMD_OK);
}

TEST_F(NNTPConnectedTest, discoversCapabilitiesOnlyAvailableInReaderMode)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"500 unknown command"});
    expect_reply("MODE READER", {"200 reader ready"});
    expect_reply("CAPABILITIES", {"101 capabilities follow", "VERSION 2", "READER", "STARTTLS", "."});
    expect_reply("STARTTLS", {"382 continue with TLS negotiation"});
    EXPECT_CALL(*m_connection, start_tls(_));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "VERSION 2", "READER", "."});

    EXPECT_EQ(NNTP_POSTOK_VAL, server_init(m_machine));
    EXPECT_EQ("200 reader ready", g_nntp.ser_line);
    EXPECT_TRUE(g_nntp.link.capabilities.available);
    EXPECT_FALSE(g_nntp.link.capabilities.has("STARTTLS"));
    EXPECT_EQ(NntpSecurity::START_TLS, g_nntp.link.security);
}

TEST_F(NNTPConnectedTest, clearsCapabilitiesWhenReaderModeDoesNotSupportDiscovery)
{
    g_nntp.link.allow_starttls = false;
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "VERSION 2", "MODE-READER", "STARTTLS", "."});
    expect_reply("MODE READER", {"200 reader ready"});
    expect_reply("CAPABILITIES", {"501 unsupported command"});

    EXPECT_EQ(NNTP_POSTOK_VAL, server_init(m_machine));
    EXPECT_FALSE(g_nntp.link.capabilities.available);
    EXPECT_FALSE(g_nntp.link.capabilities.has("STARTTLS"));
}

TEST_F(NNTPConnectedTest, skipsReaderModeWhenAlreadyReading)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("201 server ready"));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "VERSION 2", "READER", "HDR", "."});

    EXPECT_EQ(NNTP_NOPOSTOK_VAL, server_init(m_machine));
    EXPECT_EQ("201 server ready", g_nntp.ser_line);
    EXPECT_TRUE(g_nntp.link.capabilities.available);
    EXPECT_TRUE(g_nntp.link.capabilities.has("HDR"));
}

TEST_F(NNTPConnectedTest, skipsUnadvertisedReaderModeOnTransitServer)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "VERSION 2", "IHAVE", "."});

    EXPECT_EQ(NNTP_POSTOK_VAL, server_init(m_machine));
    EXPECT_TRUE(g_nntp.link.capabilities.available);
    EXPECT_FALSE(g_nntp.link.capabilities.has("READER"));
}

TEST_F(NNTPConnectedTest, preservesCapabilitiesWhenAdvertisedReaderModeIsUnsupported)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("201 server ready"));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "VERSION 2", "MODE-READER", "HDR", "."});
    expect_reply("MODE READER", {"501 unsupported mode"});

    EXPECT_EQ(NNTP_NOPOSTOK_VAL, server_init(m_machine));
    EXPECT_TRUE(g_nntp.link.capabilities.has("HDR"));
}

TEST_F(NNTPConnectedTest, fallsBackWhenDiscoveryAndReaderModeAreUnsupported)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("201 server ready"));
    expect_reply("CAPABILITIES", {"500 unknown command"});
    expect_reply("MODE READER", {"500 unknown command"});

    EXPECT_EQ(NNTP_NOPOSTOK_VAL, server_init(m_machine));
    EXPECT_EQ("201 server ready", g_nntp.ser_line);
    EXPECT_FALSE(g_nntp.link.capabilities.available);
}

TEST_F(NNTPConnectedTest, failsWhenDiscoveryClosesConnection)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"400 server shutting down"});

    EXPECT_EQ(-1, server_init(m_machine));
    EXPECT_EQ("400 server shutting down", g_nntp.ser_line);
    EXPECT_FALSE(g_nntp.link.connection);
    EXPECT_FALSE(g_nntp.link.capabilities.available);
}

TEST_F(NNTPConnectedTest, failsWhenReaderModeCapabilityRefreshClosesConnection)
{
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "VERSION 2", "MODE-READER", "."});
    expect_reply("MODE READER", {"200 reader ready"});
    expect_reply("CAPABILITIES", {"502 service unavailable"});

    EXPECT_EQ(-1, server_init(m_machine));
    EXPECT_FALSE(g_nntp.link.connection);
    EXPECT_FALSE(g_nntp.link.capabilities.available);
}

TEST_F(NNTPTest, discoversCapabilitiesFromMockServer)
{
    MockNntpServer server;
    server.expect_capabilities({"VERSION 2", "MODE-READER"});
    server.expect_mode_reader();
    server.expect_capabilities({"VERSION 2", "READER", "LIST ACTIVE NEWSGROUPS", "OVER", "HDR", "AUTHINFO USER"});
    server.expect_quit();
    server.start();
    init_nntp();
    g_nntp.link.port_number = server.port();

    ASSERT_EQ(1, nntp_connect("127.0.0.1", false));
    EXPECT_TRUE(g_nntp.link.capabilities.available);
    EXPECT_TRUE(g_nntp.link.capabilities.has("LIST", "NEWSGROUPS"));
    EXPECT_TRUE(g_nntp.link.capabilities.has("OVER"));
    EXPECT_TRUE(g_nntp.link.capabilities.has("AUTHINFO", "USER"));
    EXPECT_FALSE(g_nntp.link.capabilities.has("MODE-READER"));

    g_nntp.close(true);
    server.verify();
}

TEST_F(NNTPConnectedTest, server_init_temporarily_unavailable)
{
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("400 news.gmane.io InterNetNews NNRP server INN 2.6.3 temporarily unavailable"));

    const int result = server_init(m_machine);

    EXPECT_EQ(NNTP_GOODBYE_VAL, result);
}

TEST_F(NNTPConnectedTest, server_init_permanently_unavailable)
{
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("502 news.gmane.io InterNetNews NNRP server INN 2.6.3 permanently unavailable"));

    const int result = server_init(m_machine);

    EXPECT_EQ(NNTP_ACCESS_VAL, result);
}

TEST_F(NNTPConnectedTest, nntpConnectAccessDeniedReportsPermissionDenied)
{
    EXPECT_CALL(*m_connection, read_line(_))
        .WillOnce(Return("502 news.gmane.io InterNetNews NNRP server INN 2.6.3 permanently unavailable"));

    testing::internal::CaptureStdout();
    const int         result = nntp_connect(m_machine, false);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(-1, result);
    EXPECT_EQ("This machine does not have permission to use the news.gmane.io news server.\n\n", output);
}

TEST_F(NNTPConnectedTest, nntpConnectUnknownResponseReportsCode)
{
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("600 unfamiliar response"));

    testing::internal::CaptureStdout();
    const int         result = nntp_connect(m_machine, false);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(0, result);
    EXPECT_EQ("\nUnknown response code 600 from news.gmane.io.\n", output);
}

class NntpAuthTest : public NNTPTest
{
protected:
    void SetUp() override;
    void TearDown() override;
    void expect_authentication();

    DataSource  m_source;
    DataSource *m_saved_source{};
};

void NntpAuthTest::SetUp()
{
    NNTPTest::SetUp();
    m_saved_source = g_data_source;
    m_source.m_auth_user = "reader";
    m_source.m_auth_pass = "secret";
    g_data_source = &m_source;
    g_nntp.link.connection = m_connection;
    g_nntp.link.flags = NNTP_NEW_CMD_OK;
    g_nntp.link.allow_legacy_auth = false;
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add("AUTHINFO USER");
    g_nntp.last_command = "GROUP comp.lang.apl";
}

void NntpAuthTest::TearDown()
{
    g_data_source = m_saved_source;
    NNTPTest::TearDown();
}

void NntpAuthTest::expect_authentication()
{
    expect_reply("AUTHINFO USER reader", {"381 password required"});
    expect_reply("AUTHINFO PASS secret", {"281 authentication accepted"});
}

TEST_F(NntpAuthTest, refreshesCapabilitiesAfterAdvertisedUserPass)
{
    g_nntp.link.unsupported_commands = {"OVER"};
    InSequence sequence;
    expect_authentication();
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "OVER", "."});
    EXPECT_CALL(*m_connection, write_line(StrEq("GROUP comp.lang.apl"), _));

    EXPECT_EQ(1, nntp_handle_auth_err());
    EXPECT_EQ(NntpAuthState::AUTHENTICATED, g_nntp.link.auth_state);
    EXPECT_TRUE(g_nntp.link.capabilities.has("OVER"));
    EXPECT_FALSE(g_nntp.link.capabilities.has("AUTHINFO"));
    EXPECT_TRUE(g_nntp.link.unsupported_commands.empty());
}

TEST_F(NntpAuthTest, acceptsUserWithoutSendingPassword)
{
    m_source.m_auth_pass.clear();
    InSequence sequence;
    expect_reply("AUTHINFO USER reader", {"281 authentication accepted"});
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "."});
    EXPECT_CALL(*m_connection, write_line(StrEq("GROUP comp.lang.apl"), _));

    EXPECT_EQ(1, nntp_handle_auth_err());
    EXPECT_EQ(NntpAuthState::AUTHENTICATED, g_nntp.link.auth_state);
}

TEST_F(NntpAuthTest, rejectsUnadvertisedMethodsInStrictMode)
{
    g_nntp.link.capabilities = {};
    EXPECT_CALL(*m_connection, write_line(_, _)).Times(0);

    EXPECT_LT(nntp_handle_auth_err(), 0);
}

TEST_F(NntpAuthTest, refusesEmptyAuthinfoEvenInCompatibilityMode)
{
    g_nntp.link.allow_legacy_auth = true;
    g_nntp.link.capabilities = {};
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add("AUTHINFO");
    EXPECT_CALL(*m_connection, write_line(_, _)).Times(0);

    EXPECT_LT(nntp_handle_auth_err(), 0);
}

TEST_F(NntpAuthTest, leavesSaslOnlyServersForFutureMechanisms)
{
    g_nntp.link.allow_legacy_auth = true;
    g_nntp.link.capabilities = {};
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add("AUTHINFO SASL");
    g_nntp.link.capabilities.add("SASL PLAIN SCRAM-SHA-256");
    EXPECT_CALL(*m_connection, write_line(_, _)).Times(0);

    EXPECT_LT(nntp_handle_auth_err(), 0);
}

TEST_F(NntpAuthTest, permitsLegacyUserPassInCompatibilityMode)
{
    g_nntp.link.allow_legacy_auth = true;
    g_nntp.link.capabilities = {};
    InSequence sequence;
    expect_authentication();
    expect_reply("CAPABILITIES", {"500 unknown command"});
    EXPECT_CALL(*m_connection, write_line(StrEq("GROUP comp.lang.apl"), _));

    EXPECT_EQ(1, nntp_handle_auth_err());
    EXPECT_EQ(NntpAuthState::AUTHENTICATED, g_nntp.link.auth_state);
}

TEST_F(NntpAuthTest, sendsPasswordOnlyForPasswordRequiredReply)
{
    InSequence sequence;
    expect_reply("AUTHINFO USER reader", {"200 unrelated success"});

    EXPECT_LT(nntp_handle_auth_err(), 0);
    EXPECT_EQ(NntpAuthState::UNAUTHENTICATED, g_nntp.link.auth_state);
}

TEST_F(NntpAuthTest, requiresAuthenticationAcceptedAfterPassword)
{
    InSequence sequence;
    expect_reply("AUTHINFO USER reader", {"381 password required"});
    expect_reply("AUTHINFO PASS secret", {"381 invalid continuation"});

    EXPECT_LT(nntp_handle_auth_err(), 0);
    EXPECT_EQ(NntpAuthState::UNAUTHENTICATED, g_nntp.link.auth_state);
}

TEST_F(NntpAuthTest, doesNotRecursivelyAuthenticateAnAuthinfoChallenge)
{
    InSequence sequence;
    expect_reply("AUTHINFO USER reader", {"480 invalid authentication challenge"});

    EXPECT_LT(nntp_handle_auth_err(), 0);
}

TEST_F(NntpAuthTest, doesNotAuthenticateAgainAfterSuccess)
{
    g_nntp.link.auth_state = NntpAuthState::AUTHENTICATED;
    EXPECT_CALL(*m_connection, write_line(_, _)).Times(0);

    EXPECT_LT(nntp_handle_auth_err(), 0);
}

TEST_F(NntpAuthTest, refusesCleartextWhenTlsIsRequired)
{
    g_nntp.link.require_tls_for_auth = true;
    g_nntp.link.allow_starttls = false;
    EXPECT_CALL(*m_connection, write_line(_, _)).Times(0);

    EXPECT_LT(nntp_handle_auth_err(), 0);
    EXPECT_EQ(483, nntp_response_code(g_nntp.ser_line));
}

TEST_F(NntpAuthTest, closeClearsAuthenticationState)
{
    g_nntp.link.auth_state = NntpAuthState::AUTHENTICATED;

    g_nntp.close(false);

    EXPECT_EQ(NntpAuthState::UNAUTHENTICATED, g_nntp.link.auth_state);
}

TEST_F(NntpAuthTest, doesNotUpgradeAfterAuthentication)
{
    g_nntp.link.auth_state = NntpAuthState::AUTHENTICATED;
    g_nntp.link.capabilities.add("STARTTLS");
    EXPECT_CALL(*m_connection, write_line(_, _)).Times(0);

    EXPECT_LT(nntp_start_tls(), 0);
}

TEST_F(NntpAuthTest, selectsAuthMethodAfterRequiredTlsUpgrade)
{
    g_nntp.link.require_tls_for_auth = true;
    g_nntp.link.capabilities = {};
    g_nntp.link.capabilities.available = true;
    g_nntp.link.capabilities.add("STARTTLS");
    g_nntp.link.capabilities.add("AUTHINFO SASL");
    InSequence sequence;
    expect_reply("STARTTLS", {"382 continue with TLS negotiation"});
    EXPECT_CALL(*m_connection, start_tls(_));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "AUTHINFO USER", "."});
    expect_authentication();
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "."});
    EXPECT_CALL(*m_connection, write_line(StrEq("GROUP comp.lang.apl"), _));

    EXPECT_EQ(1, nntp_handle_auth_err());
    EXPECT_EQ(NntpSecurity::START_TLS, g_nntp.link.security);
    EXPECT_EQ(NntpAuthState::AUTHENTICATED, g_nntp.link.auth_state);
}

TEST_F(NntpAuthTest, acceptsImplicitTlsForPasswordAuthentication)
{
    g_nntp.link.require_tls_for_auth = true;
    g_nntp.link.allow_starttls = false;
    g_nntp.link.security = NntpSecurity::IMPLICIT_TLS;
    InSequence sequence;
    expect_authentication();
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "."});
    EXPECT_CALL(*m_connection, write_line(StrEq("GROUP comp.lang.apl"), _));

    EXPECT_EQ(1, nntp_handle_auth_err());
    EXPECT_EQ(NntpAuthState::AUTHENTICATED, g_nntp.link.auth_state);
}

TEST_F(NntpAuthTest, doesNotRepeatAuthenticationForAnotherChallenge)
{
    InSequence sequence;
    expect_reply("GROUP comp.lang.apl", {"480 authentication required"});
    expect_authentication();
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "."});
    expect_reply("GROUP comp.lang.apl", {"480 still denied"});

    ASSERT_EQ(1, g_nntp.command("GROUP comp.lang.apl"));
    EXPECT_LE(g_nntp.check(), 0);
    EXPECT_EQ(480, nntp_response_code(g_nntp.ser_line));
}

TEST_F(NntpAuthTest, doesNotReplayReaderModeAfterAuthentication)
{
    configure_factory_create(m_connection);
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "MODE-READER", "AUTHINFO USER", "."});
    expect_reply("MODE READER", {"480 authentication required"});
    expect_authentication();
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "."});

    EXPECT_EQ(200, server_init(m_machine));
    EXPECT_EQ(NntpAuthState::AUTHENTICATED, g_nntp.link.auth_state);
}

TEST_F(NntpAuthTest, skipsReaderModeAfterDiscoveryAuthentication)
{
    configure_factory_create(m_connection);
    g_nntp.link.allow_legacy_auth = true;
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"480 authentication required"});
    expect_authentication();
    expect_reply("CAPABILITIES", {"101 capabilities follow", "MODE-READER", "."});

    EXPECT_EQ(200, server_init(m_machine));
    EXPECT_EQ(NntpAuthState::AUTHENTICATED, g_nntp.link.auth_state);
}

TEST_F(NntpAuthTest, restartsUserPassAfterPasswordRequiresTls)
{
    g_nntp.link.capabilities.add("STARTTLS");
    InSequence sequence;
    expect_reply("AUTHINFO USER reader", {"381 password required"});
    expect_reply("AUTHINFO PASS secret", {"483 encryption required"});
    expect_reply("STARTTLS", {"382 continue with TLS negotiation"});
    EXPECT_CALL(*m_connection, start_tls(_));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "AUTHINFO USER", "."});
    expect_authentication();
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "."});
    EXPECT_CALL(*m_connection, write_line(StrEq("GROUP comp.lang.apl"), _));

    EXPECT_EQ(1, nntp_handle_auth_err());
    EXPECT_EQ(NntpSecurity::START_TLS, g_nntp.link.security);
}

TEST_F(NntpAuthTest, reselectsMethodAfterAuthinfoRequiresTls)
{
    g_nntp.link.capabilities.add("STARTTLS");
    InSequence sequence;
    expect_reply("AUTHINFO USER reader", {"483 encryption required"});
    expect_reply("STARTTLS", {"382 continue with TLS negotiation"});
    EXPECT_CALL(*m_connection, start_tls(_));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "AUTHINFO SASL", "SASL SCRAM-SHA-256", "."});

    EXPECT_LT(nntp_handle_auth_err(), 0);
    EXPECT_EQ(NntpSecurity::START_TLS, g_nntp.link.security);
    EXPECT_EQ(NntpAuthState::UNAUTHENTICATED, g_nntp.link.auth_state);
}

TEST_F(NntpAuthTest, failsStartupWhenPostAuthDiscoveryFailsInReaderMode)
{
    configure_factory_create(m_connection);
    InSequence sequence;
    EXPECT_CALL(*m_connection, read_line(_)).WillOnce(Return("200 server ready"));
    expect_reply("CAPABILITIES", {"101 capabilities follow", "MODE-READER", "AUTHINFO USER", "."});
    expect_reply("MODE READER", {"480 authentication required"});
    expect_authentication();
    expect_reply("CAPABILITIES", {"502 discovery denied"});

    EXPECT_EQ(502, server_init(m_machine));
}

TEST_F(NntpAuthTest, authenticatesOnceWhenTlsDiscoveryNeedsCredentials)
{
    g_nntp.link.require_tls_for_auth = true;
    g_nntp.link.allow_legacy_auth = true;
    g_nntp.link.capabilities.add("STARTTLS");
    InSequence sequence;
    expect_reply("STARTTLS", {"382 continue with TLS negotiation"});
    EXPECT_CALL(*m_connection, start_tls(_));
    expect_reply("CAPABILITIES", {"480 authentication required"});
    expect_authentication();
    expect_reply("CAPABILITIES", {"101 capabilities follow", "READER", "."});
    EXPECT_CALL(*m_connection, write_line(StrEq("GROUP comp.lang.apl"), _));

    EXPECT_EQ(1, nntp_handle_auth_err());
    EXPECT_EQ(NntpSecurity::START_TLS, g_nntp.link.security);
    EXPECT_EQ(NntpAuthState::AUTHENTICATED, g_nntp.link.auth_state);
}

TEST_F(NNTPTest, startupClearsPreviousAuthenticationState)
{
    configure_factory_create(nullptr);
    g_nntp.link.auth_state = NntpAuthState::AUTHENTICATED;

    EXPECT_EQ(-1, server_init(m_machine));
    EXPECT_EQ(NntpAuthState::UNAUTHENTICATED, g_nntp.link.auth_state);
}

class NntpTlsLoopbackTest : public NNTPTest
{
protected:
    void SetUp() override;
    void TearDown() override;
    void set_ca_file(const std::string &value);

    fs::path    m_certificate;
    std::string m_old_ca_file;
};

void NntpTlsLoopbackTest::set_ca_file(const std::string &value)
{
#ifdef _WIN32
    ASSERT_EQ(0, _putenv_s("SSL_CERT_FILE", value.c_str()));
#else
    ASSERT_EQ(0, value.empty() ? unsetenv("SSL_CERT_FILE") : setenv("SSL_CERT_FILE", value.c_str(), 1));
#endif
}

void NntpTlsLoopbackTest::SetUp()
{
    NNTPTest::SetUp();
    init_nntp();
    const char *old_value = std::getenv("SSL_CERT_FILE");
    m_old_ca_file = old_value ? old_value : "";
    m_certificate = fs::path{TRN_TEST_TMP_DIR} / "NntpTlsLoopbackTest" /
                    testing::UnitTest::GetInstance()->current_test_info()->name() / "ca.pem";
    fs::create_directories(m_certificate.parent_path());
    std::ofstream{m_certificate} << NNTP_TEST_CERTIFICATE;
    set_ca_file(m_certificate.string());
}

void NntpTlsLoopbackTest::TearDown()
{
    g_nntp.close(false);
    set_ca_file(m_old_ca_file);
    std::error_code ec;
    fs::remove_all(m_certificate.parent_path(), ec);
    NNTPTest::TearDown();
}

TEST_F(NntpTlsLoopbackTest, readsArticleThroughStartTls)
{
    MockNntpServer server;
    server.expect_capabilities({"READER", "STARTTLS"});
    server.expect_starttls();
    server.expect_capabilities({"READER"});
    server.expect_group("comp.lang.apl", 1, 1, 1);
    server.expect_body(1, {"encrypted article", "second line"});
    server.expect_quit();
    server.start();
    g_nntp.link.port_number = server.port();

    ASSERT_EQ(1, nntp_connect("localhost", false));
    EXPECT_EQ(NntpSecurity::START_TLS, g_nntp.link.security);
    ASSERT_EQ(1, g_nntp.command("GROUP comp.lang.apl"));
    ASSERT_EQ(1, g_nntp.check());
    ASSERT_EQ(1, g_nntp.command("BODY 1"));
    ASSERT_EQ(1, g_nntp.check());
    std::string line;
    ASSERT_EQ(NGSR_FULL_LINE, g_nntp.gets(line, NNTP_STRLEN));
    EXPECT_EQ("encrypted article", line);
    ASSERT_EQ(NGSR_FULL_LINE, g_nntp.gets(line, NNTP_STRLEN));
    EXPECT_EQ("second line", line);
    nntp_finish_list();
    g_nntp.close(true);
    server.verify();
}

TEST_F(NntpTlsLoopbackTest, rejectsUntrustedStartTlsCertificate)
{
    set_ca_file((m_certificate.parent_path() / "absent.pem").string());
    MockNntpServer server;
    server.expect_capabilities({"READER", "STARTTLS"});
    server.expect_starttls(true);
    server.start();
    g_nntp.link.port_number = server.port();

    EXPECT_EQ(0, nntp_connect("localhost", false));
    EXPECT_FALSE(g_nntp.link.connection);
    server.verify();
}

TEST_F(NntpTlsLoopbackTest, rejectsStartTlsCertificateForAnotherHost)
{
    MockNntpServer server;
    server.expect_capabilities({"READER", "STARTTLS"});
    server.expect_starttls(true);
    server.start();
    g_nntp.link.port_number = server.port();

    EXPECT_EQ(0, nntp_connect("127.0.0.1", false));
    EXPECT_FALSE(g_nntp.link.connection);
    server.verify();
}

TEST_F(NntpTlsLoopbackTest, readsArticleThroughImplicitTls)
{
    MockNntpServer server;
    server.use_implicit_tls();
    server.expect_capabilities({"READER"});
    server.expect_group("comp.lang.apl", 1, 1, 1);
    server.expect_body(1, {"encrypted article", "second line"});
    server.expect_quit();
    server.start();
    g_nntp.link.port_number = server.port();
    g_nntp.link.implicit_tls = true;
    g_nntp.link.allow_starttls = false;

    ASSERT_EQ(1, nntp_connect("localhost", false));
    EXPECT_EQ(NntpSecurity::IMPLICIT_TLS, g_nntp.link.security);
    ASSERT_EQ(1, g_nntp.command("GROUP comp.lang.apl"));
    ASSERT_EQ(1, g_nntp.check());
    ASSERT_EQ(1, g_nntp.command("BODY 1"));
    ASSERT_EQ(1, g_nntp.check());
    std::string line;
    ASSERT_EQ(NGSR_FULL_LINE, g_nntp.gets(line, NNTP_STRLEN));
    EXPECT_EQ("encrypted article", line);
    ASSERT_EQ(NGSR_FULL_LINE, g_nntp.gets(line, NNTP_STRLEN));
    EXPECT_EQ("second line", line);
    nntp_finish_list();
    g_nntp.close(true);
    server.verify();
}

TEST_F(NntpTlsLoopbackTest, rejectsUntrustedImplicitTlsCertificate)
{
    set_ca_file((m_certificate.parent_path() / "absent.pem").string());
    MockNntpServer server;
    server.use_implicit_tls(true);
    server.start();
    g_nntp.link.port_number = server.port();
    g_nntp.link.implicit_tls = true;

    EXPECT_EQ(0, nntp_connect("localhost", false));
    EXPECT_FALSE(g_nntp.link.connection);
    server.verify();
}

TEST_F(NntpTlsLoopbackTest, rejectsImplicitTlsCertificateForAnotherHost)
{
    MockNntpServer server;
    server.use_implicit_tls(true);
    server.start();
    g_nntp.link.port_number = server.port();
    g_nntp.link.implicit_tls = true;

    EXPECT_EQ(0, nntp_connect("127.0.0.1", false));
    EXPECT_FALSE(g_nntp.link.connection);
    server.verify();
}
