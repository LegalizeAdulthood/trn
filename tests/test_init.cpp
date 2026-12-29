// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <config/common.h>
#include <config/get_user_info.h>
#include <trn/init.h>
#include <trn/util.h>
#include <util/env-internal.h>
#include <util/util2.h>

#include <support/mock_env.h>
#include <tests/test_config.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

using namespace testing;

namespace
{

using Environment = StrictMock<trn::testing::MockEnvironment>;

struct InitTest : Test
{
protected:
    void TearDown() override
    {
        g_home_dir.clear();
        g_tmp_dir.clear();
        g_login_name.clear();
        g_real_name.clear();
        g_local_host.clear();
        g_p_host_name.clear();
        g_dot_dir.clear();
        g_trn_dir.clear();
        g_lib.clear();
        g_rn_lib.clear();
    }

    void expect_env(const char *name, const char *value)
    {
        m_env.expect_env(name, value);
    }
    void expect_no_envars(std::initializer_list<const char *> envars)
    {
        m_env.expect_no_envars(envars);
    }

    Environment           m_env;
    std::function<bool()> m_failed_fn{[] { return false; }};
    std::function<bool()> m_succeeded_fn{[] { return true; }};
    std::function<bool()> m_set_name_fn{[]
                                        {
                                            g_login_name = TRN_TEST_LOGIN_NAME;
                                            g_real_name = TRN_TEST_REAL_NAME;
                                            return true;
                                        }};
};

} // namespace

TEST_F(InitTest, homeDirFromHOME)
{
    const char *home{"C:\\users\\bonzo"};
    expect_env("HOME", home);
    expect_no_envars({"DOTDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR", "USER", USERNAME});

    env_init(true);

    ASSERT_EQ(home, g_home_dir);
}

TEST_F(InitTest, homeDirFromLOGDIR)
{
    const char *log_dir{"C:\\users\\bonzo"};
    expect_env("LOGDIR", log_dir);
    expect_no_envars({"DOTDIR", "HOME", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR", "USER", USERNAME});

    env_init(true);

    ASSERT_EQ(log_dir, g_home_dir);
}

TEST_F(InitTest, tempDirFromTMPDIR)
{
    const char *tmp_dir{"C:\\tmp"};
    expect_env("TMPDIR", tmp_dir);
    expect_no_envars(
        {"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "LOGNAME", "NETSPEED", "TRNDIR", "USER", USERNAME});

    env_init(true);

    ASSERT_EQ(tmp_dir, g_tmp_dir);
}

TEST_F(InitTest, tempDirFromTMP)
{
    const char *tmp{"C:\\tmp"};
    expect_env("TMP", tmp);
    expect_no_envars(
        {"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "LOGNAME", "NETSPEED", "TMPDIR", "TRNDIR", "USER", USERNAME});

    env_init(true);

    ASSERT_EQ(tmp, g_tmp_dir);
}

TEST_F(InitTest, tempDirFromDefault)
{
    const char *default_value{"/tmp"};
    expect_no_envars({"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR",
                      "USER", USERNAME});

    env_init(true);

    ASSERT_EQ(default_value, g_tmp_dir);
}

TEST_F(InitTest, loginNameFromUSER)
{
    expect_env("USER", TRN_TEST_LOGIN_NAME);
    expect_no_envars({"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "NETSPEED", "TMP", "TMPDIR", "TRNDIR"});

    env_init(true, m_succeeded_fn, m_failed_fn);

    ASSERT_EQ(TRN_TEST_LOGIN_NAME, g_login_name);
}

TEST_F(InitTest, loginNameFromLOGNAME)
{
    const char *login_name{TRN_TEST_LOGIN_NAME};
    expect_env("LOGNAME", login_name);
    expect_no_envars({"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "NETSPEED", "TMP", "TMPDIR", "TRNDIR", "USER"});

    env_init(true, m_succeeded_fn, m_failed_fn);

    ASSERT_EQ(login_name, g_login_name);
}

TEST_F(InitTest, emptyUserFallsBackToLogname)
{
    expect_env("USER", "");
    expect_env("LOGNAME", TRN_TEST_LOGIN_NAME);
    expect_no_envars(
        {"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "NETSPEED", "TMP", "TMPDIR", "TRNDIR", USERNAME});

    env_init(true, m_succeeded_fn, m_failed_fn);

    EXPECT_EQ(TRN_TEST_LOGIN_NAME, g_login_name);
}

TEST_F(InitTest, strictStartupReplacesLaxLoginWithOsAccount)
{
    const std::string prior_login = "trn-test-lax-login";
    g_login_name = prior_login;
    expect_no_envars(
        {"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "NETSPEED", "TMP", "TMPDIR", "TRNDIR", USERNAME});

    env_init(false, m_succeeded_fn, m_failed_fn);

    EXPECT_NE(prior_login, g_login_name);
    EXPECT_FALSE(g_login_name.empty());
}

#ifdef _WIN32
TEST_F(InitTest, loginNameFromUSERNAME)
{
    const char *login_name{TRN_TEST_LOGIN_NAME};
    expect_env(USERNAME, login_name);
    expect_no_envars(
        {"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR", "USER"});

    env_init(true);

    ASSERT_EQ(login_name, g_login_name);
}

TEST_F(InitTest, homeDirFromHOMEDRIVEandHOMEPATH)
{
    const char *home_drive{"C:"};
    const char *home_path{"\\Users\\Bonzo"};
    expect_env(HOMEDRIVE, home_drive);
    expect_env(HOMEPATH, home_path);
    expect_no_envars({"DOTDIR", "HOME", "LOGDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR", "USER", USERNAME});

    env_init(true);

    ASSERT_EQ(std::string{home_drive} + home_path, g_home_dir);
}
#else
TEST_F(InitTest, homeDirFromOsAccount)
{
    const UserInfo account = get_user_info(get_login_name());
    if (account.home.empty())
    {
        GTEST_SKIP() << "The OS account has no home directory";
    }
    expect_env("DOTDIR", TRN_TEST_TMP_DIR);
    expect_no_envars({"HOME", "LOGDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR", "USER"});

    env_init(true);

    EXPECT_EQ(account.home.string(), g_home_dir);
}
#endif

TEST_F(InitTest, namesFromFailedUserNameLookup)
{
    expect_no_envars({"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR",
                      "USER", USERNAME});

    const bool fully_successful = env_init(true, m_failed_fn, m_failed_fn);

    ASSERT_FALSE(fully_successful);
    ASSERT_TRUE(g_login_name.empty()) << "g_login_name = '" << g_login_name << '\'';
    ASSERT_TRUE(g_real_name.empty()) << "g_real_name = '" << g_real_name << '\'';
}

TEST_F(InitTest, namesFromSucessfulUserNameLookup)
{
    const char *login_name{TRN_TEST_LOGIN_NAME};
    const char *real_name{TRN_TEST_REAL_NAME};
    auto        user_name_fn = [&]
    {
        g_login_name = login_name;
        g_real_name = real_name;
        return true;
    };
    expect_no_envars({"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR",
                      "USER", USERNAME});

    const bool fully_successful = env_init(true, user_name_fn, m_failed_fn);

    ASSERT_FALSE(fully_successful);
    ASSERT_EQ(login_name, g_login_name);
    ASSERT_EQ(real_name, g_real_name);
}

TEST_F(InitTest, emptyHostNamesFromFailedHostFn)
{
    expect_no_envars({"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR",
                      "USER", USERNAME});

    const bool fully_successful = env_init(true, m_set_name_fn, m_failed_fn);

    ASSERT_FALSE(fully_successful);
    ASSERT_TRUE(g_local_host.empty()) << "g_local_host = '" << g_local_host << '\'';
    ASSERT_TRUE(g_p_host_name.empty()) << "g_p_host_name = '" << g_p_host_name << '\'';
}

TEST_F(InitTest, hostNamesFromSuccessfulHostFn)
{
    const char *local_host{"fractal"};
    const char *p_host_name{"news.gmane.io"};
    auto        host_name_fn = [&]
    {
        g_local_host = local_host;
        g_p_host_name = p_host_name;
        return true;
    };
    expect_no_envars({"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR",
                      "USER", USERNAME});

    const bool fully_successful = env_init(true, m_set_name_fn, host_name_fn);

    ASSERT_TRUE(fully_successful);
    ASSERT_EQ(local_host, g_local_host);
    ASSERT_EQ(p_host_name, g_p_host_name);
}

TEST_F(InitTest, homeDirFromInit2)
{
    expect_no_envars({"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR",
                      "USER", USERNAME});

    env_init(true, m_failed_fn, m_failed_fn);

    ASSERT_EQ(std::string{"/"}, g_home_dir);
}

TEST_F(InitTest, dotDirFromDOTDIR)
{
    const char *dot_dir{"/home/users/bonzo"};
    expect_env("DOTDIR", dot_dir);
    expect_no_envars(
        {"HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR", "USER", USERNAME});

    env_init(true, m_failed_fn, m_failed_fn);

    ASSERT_EQ(dot_dir, g_dot_dir);
}

TEST_F(InitTest, trnDirFromTRNDIR)
{
    const char *trn_dir{"/home/users/bonzo/.trn"};
    expect_env("TRNDIR", trn_dir);
    expect_no_envars(
        {"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "USER", USERNAME});

    env_init(true, m_failed_fn, m_failed_fn);

    ASSERT_EQ(trn_dir, g_trn_dir);
}

TEST_F(InitTest, trnDirFromDefaultValue)
{
    // Default value is expanded from %.
    const char *dot_dir{"/home/users/bonzo"};
    expect_env("DOTDIR", dot_dir);
    const std::string trn_dir{std::string{dot_dir} + "/.trn"};
    expect_no_envars(
        {"HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR", "USER", USERNAME});

    env_init(true, m_failed_fn, m_failed_fn);

    ASSERT_EQ(trn_dir, g_trn_dir);
}

TEST_F(InitTest, libDirFromConfiguration)
{
    const char *lib_dir{NEWS_LIB};
    expect_no_envars({"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR",
                      "USER", USERNAME});

    env_init(true, m_failed_fn, m_failed_fn);

    ASSERT_EQ(lib_dir, g_lib);
}

TEST_F(InitTest, rnLibDirFromConfiguration)
{
    g_lib = file_exp(NEWS_LIB);
    std::string rn_lib_dir{file_exp(PRIVATE_LIB)};
    expect_no_envars({"DOTDIR", "HOME", HOMEDRIVE, HOMEPATH, "LOGDIR", "LOGNAME", "NETSPEED", "TMP", "TMPDIR", "TRNDIR",
                      "USER", USERNAME});

    env_init(true, m_failed_fn, m_failed_fn);

    ASSERT_EQ(rn_lib_dir, g_rn_lib);
}
