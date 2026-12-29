// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/kfile.h>

#include <trn/cache.h>
#include <trn/file-contents.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/opt.h>
#include <trn/rcstuff.h>
#include <trn/respond.h>
#include <trn/rt-process.h>
#include <trn/rthread.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <util/env.h>

#include <tests/test_config.h>

#include <support/mock_env.h>

#include <gtest/gtest.h>

#include <cstdio>
#include <ctime>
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

class KillFileEditTest : public testing::Test
{
protected:
    void SetUp() override
    {
        m_old_in_ng = g_in_ng;
        m_old_kf_state = g_kill_store.state;
        m_old_kfs_thread_change_set = g_kill_store.thread_change_set;
        m_old_kf_change_thread_cnt = g_kill_store.change_thread_cnt;
        m_old_local_kfp = g_kill.local_kfp;
        m_old_msg_id_hash = g_msg_id_hash;
        m_old_article_list = g_cache.article_list;
        m_old_newsgroup_ptr = g_newsgroup_ptr;
        m_old_priv_dir = g_priv_dir;
        m_old_trn_dir = g_trn_dir;
        m_old_newsgroup_dir = g_newsgroup_dir;
        m_old_kill_first = g_kill.first;
        m_old_first_art = g_first_art;
        m_old_last_art = g_last_art;
        m_old_force_last = g_force_last;
        m_old_general_mode = g_general_mode;
        m_old_mode = g_mode;
        m_old_background_threading = option_value(OI_BACKGROUND_THREADING);
        m_old_first_subject = g_subj.first;
        m_old_verbose = g_verbose;
        m_old_novice_delays = g_novice_delays;
        m_old_tc_cr = g_tc_CR;
        m_old_tc_cd = g_tc_CD;
        m_old_tc_ho = g_tc_HO;
        m_old_tc_cm = g_tc_CM;
        m_old_tc_lines = g_tc_LINES;
        m_old_term_line = g_term_line;
        m_old_term_col = g_term_col;
        m_old_term_scrolled = g_term_scrolled;

        const testing::TestInfo *test_info = testing::UnitTest::GetInstance()->current_test_info();
        m_output_dir = fs::path{TRN_TEST_TMP_DIR} / test_info->test_suite_name() / test_info->name();

        std::error_code error;
        fs::remove_all(m_output_dir, error);

        g_in_ng = false;
        g_kill_store.state = KFS_NONE;
        g_kill_store.thread_change_set = KFS_NONE;
        g_kill_store.change_thread_cnt = 0;
        g_kill.local_kfp = nullptr;
        g_msg_id_hash = new HashTable(17, msg_id_cmp);
        g_cache.article_list.clear();
        g_newsgroup_ptr = nullptr;
        g_priv_dir.clear();
        g_trn_dir.clear();
        g_newsgroup_dir.clear();
        g_kill.first = ArticleNum{};
        g_first_art = ArticleNum{};
        g_last_art = ArticleNum{};
        g_force_last = false;
        g_general_mode = GM_READ;
        g_mode = MM_NONE;
        g_subj.first = nullptr;
        g_verbose = false;
        g_novice_delays = false;
        g_tc_CR = "\r";
        g_tc_CD = {};
        g_tc_HO = "";
        g_tc_CM = "";
        g_tc_LINES = 0;
    }

    void TearDown() override
    {
        if (g_kill.local_kfp != m_old_local_kfp)
        {
            g_kill.close(KF_LOCAL);
        }
        if (g_msg_id_hash != nullptr && g_msg_id_hash != m_old_msg_id_hash)
        {
            delete g_msg_id_hash;
        }

        g_in_ng = m_old_in_ng;
        g_kill_store.state = m_old_kf_state;
        g_kill_store.thread_change_set = m_old_kfs_thread_change_set;
        g_kill_store.change_thread_cnt = m_old_kf_change_thread_cnt;
        g_kill.local_kfp = m_old_local_kfp;
        g_msg_id_hash = m_old_msg_id_hash;
        g_cache.article_list = m_old_article_list;
        g_newsgroup_ptr = m_old_newsgroup_ptr;
        g_priv_dir = m_old_priv_dir;
        g_trn_dir = m_old_trn_dir;
        g_newsgroup_dir = m_old_newsgroup_dir;
        g_kill.first = m_old_kill_first;
        g_first_art = m_old_first_art;
        g_last_art = m_old_last_art;
        g_force_last = m_old_force_last;
        g_general_mode = m_old_general_mode;
        g_mode = m_old_mode;
        set_option(OI_BACKGROUND_THREADING, m_old_background_threading);
        g_subj.first = m_old_first_subject;
        g_verbose = m_old_verbose;
        g_novice_delays = m_old_novice_delays;
        g_tc_CR = m_old_tc_cr;
        g_tc_CD = m_old_tc_cd;
        g_tc_HO = m_old_tc_ho;
        g_tc_CM = m_old_tc_cm;
        g_tc_LINES = m_old_tc_lines;
        g_term_line = m_old_term_line;
        g_term_col = m_old_term_col;
        g_term_scrolled = m_old_term_scrolled;

        std::error_code error;
        fs::remove_all(m_output_dir, error);
    }

    void expect_editor()
    {
        m_env.expect_no_envar("EDITOR");
        m_env.expect_env("VISUAL", ":");
    }

    trn::testing::MockEnvironment m_env;
    fs::path                      m_output_dir;
    bool                          m_old_in_ng{};
    KillFileStateFlags            m_old_kf_state{};
    KillFileStateFlags            m_old_kfs_thread_change_set{};
    int                           m_old_kf_change_thread_cnt{};
    std::FILE                    *m_old_local_kfp{};
    HashTable                    *m_old_msg_id_hash{};
    std::map<ArticleNum, Article> m_old_article_list;
    NewsgroupData                *m_old_newsgroup_ptr{};
    std::string                   m_old_priv_dir;
    std::string                   m_old_trn_dir;
    std::string                   m_old_newsgroup_dir;
    ArticleNum                    m_old_kill_first{};
    ArticleNum                    m_old_first_art{};
    ArticleNum                    m_old_last_art{};
    bool                          m_old_force_last{};
    GeneralMode                   m_old_general_mode{};
    MinorMode                     m_old_mode{};
    std::string                   m_old_background_threading;
    Subject                      *m_old_first_subject{};
    bool                          m_old_verbose{};
    bool                          m_old_novice_delays{};
    std::string_view              m_old_tc_cr;
    std::string_view              m_old_tc_cd;
    std::string_view              m_old_tc_ho;
    std::string_view              m_old_tc_cm;
    int                           m_old_tc_lines{};
    int                           m_old_term_line{};
    int                           m_old_term_col{};
    int                           m_old_term_scrolled{};
};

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

TEST_F(KillFileEditTest, createsLocalKillFileDirectory)
{
    const fs::path    kill_file = m_output_dir / "local" / "KILL";
    const std::string kill_file_name = kill_file.generic_string();

    g_in_ng = true;
    m_env.expect_env_repeatedly("KILLLOCAL", kill_file_name.c_str());
    expect_editor();

    edit_kill_file();

    EXPECT_TRUE(fs::exists(kill_file.parent_path()));
}

TEST_F(KillFileEditTest, defaultLocalKillFileUsesPrivateNewsgroupDirectory)
{
    using ::testing::Return;
    using ::testing::StrEq;

    g_in_ng = true;
    g_priv_dir = (m_output_dir / "News").generic_string();
    g_newsgroup_dir = "comp/lang/cpp";
    const fs::path kill_file = fs::path{g_priv_dir} / "comp" / "lang" / "cpp" / "KILL";

    EXPECT_CALL(m_env.getter, Call(StrEq("KILLLOCAL"))).WillRepeatedly(Return(nullptr));
    expect_editor();

    edit_kill_file();

    EXPECT_TRUE(fs::exists(kill_file.parent_path()));
}

TEST_F(KillFileEditTest, createsGlobalKillFileDirectory)
{
    const fs::path    kill_file = m_output_dir / "global" / "KILL";
    const std::string kill_file_name = kill_file.generic_string();

    g_in_ng = false;
    m_env.expect_env_repeatedly("KILLGLOBAL", kill_file_name.c_str());
    expect_editor();

    edit_kill_file();

    EXPECT_TRUE(fs::exists(kill_file.parent_path()));
}

TEST_F(KillFileEditTest, defaultGlobalKillFileUsesPrivateDirectory)
{
    using ::testing::Return;
    using ::testing::StrEq;

    g_in_ng = false;
    g_priv_dir = (m_output_dir / "News").generic_string();
    const fs::path kill_file = fs::path{g_priv_dir} / "KILL";

    EXPECT_CALL(m_env.getter, Call(StrEq("KILLGLOBAL"))).WillRepeatedly(Return(nullptr));
    expect_editor();

    edit_kill_file();

    EXPECT_TRUE(fs::exists(kill_file.parent_path()));
}

TEST_F(KillFileEditTest, appendLocalKillFileWritesConfiguredPath)
{
    const fs::path    kill_file = m_output_dir / "local-append" / "KILL";
    const std::string kill_file_name = kill_file.generic_string();
    fs::create_directories(kill_file.parent_path());
    std::ofstream{kill_file} << "/old/j";

    m_env.expect_env_repeatedly("KILLLOCAL", kill_file_name.c_str());

    testing::internal::CaptureStdout();
    g_kill_store.append("/new/j", KF_LOCAL);
    (void) testing::internal::GetCapturedStdout();

    EXPECT_EQ("/old/j\n/new/j\n", file_contents(kill_file));
    EXPECT_NE(nullptr, g_kill.local_kfp);
    EXPECT_TRUE(g_kill_store.state & KFS_NORMAL_LINES);
}

TEST_F(KillFileEditTest, rewriteLocalKillFileWritesThreadCommand)
{
    const fs::path    kill_file = m_output_dir / "local-rewrite" / "KILL";
    const std::string kill_file_name = kill_file.generic_string();

    Newsrc newsrc{};
    newsrc.name = "news.example";
    NewsgroupData newsgroup{};
    newsgroup.m_rc = &newsrc;
    newsgroup.m_to_read = ArticleUnread{1};
    g_newsgroup_ptr = &newsgroup;
    g_last_art = ArticleNum{42};
    g_kill_store.state = KFS_LOCAL_CHANGES | KFS_THREAD_LINES;

    Article *article = g_cache.ptr(ArticleNum{1});
    article->m_msg_id = "<case@example.com>";
    article->m_flags = AF_EXISTS;
    article->m_auto_flags = AUTO_SEL_THD;
    g_msg_id_hash->store(article->msg_id_view(), {reinterpret_cast<char *>(article), 0});

    m_env.expect_env_repeatedly("KILLLOCAL", kill_file_name.c_str());

    testing::internal::CaptureStdout();
    g_kill.kill_unwanted(ArticleNum{1}, "", false);
    (void) testing::internal::GetCapturedStdout();

    EXPECT_EQ("THRU news.example 42\n<case@example.com> T+\n", file_contents(kill_file));
}

TEST_F(KillFileEditTest, enteringLocalKillFileParsesThruArticleNumber)
{
    const fs::path    kill_file = m_output_dir / "local-thru" / "KILL";
    const std::string kill_file_name = kill_file.generic_string();
    const fs::path    global_kill_file = m_output_dir / "global-thru" / "KILL";
    const std::string global_kill_file_name = global_kill_file.generic_string();

    fs::create_directories(kill_file.parent_path());
    std::ofstream{kill_file} << "THRU news.example  12junk\n";

    Newsrc newsrc{};
    newsrc.name = "news.example";
    NewsgroupData newsgroup{};
    newsgroup.m_rc = &newsrc;
    newsgroup.m_to_read = ArticleUnread{1};
    g_newsgroup_ptr = &newsgroup;
    g_first_art = ArticleNum{1};
    g_last_art = ArticleNum{42};

    m_env.expect_env_repeatedly("KILLLOCAL", kill_file_name.c_str());
    m_env.expect_env_repeatedly("KILLGLOBAL", global_kill_file_name.c_str());
    g_kill.open(KF_LOCAL);

    testing::internal::CaptureStdout();
    g_kill.kill_unwanted(ArticleNum{1}, "", true);
    (void) testing::internal::GetCapturedStdout();

    EXPECT_EQ(13, g_kill.first.value_of());
}

TEST_F(KillFileEditTest, editLocalKillFileAppliesThreadCommand)
{
    const fs::path    kill_file = m_output_dir / "local-edit" / "KILL";
    const std::string kill_file_name = kill_file.generic_string();

    fs::create_directories(kill_file.parent_path());
    std::ofstream{kill_file} << "<case@example.com> T+\n";

    g_in_ng = true;
    Article *article = g_cache.ptr(ArticleNum{1});
    article->m_msg_id = "<case@example.com>";
    g_msg_id_hash->store(article->msg_id_view(), {reinterpret_cast<char *>(article), 0});

    m_env.expect_env_repeatedly("KILLLOCAL", kill_file_name.c_str());
    expect_editor();

    testing::internal::CaptureStdout();
    edit_kill_file();
    (void) testing::internal::GetCapturedStdout();

    EXPECT_TRUE((article->m_auto_flags & AUTO_SEL_THD) != 0);
}

TEST_F(KillFileEditTest, leadingSpaceSwitchCommandAppliesSwitch)
{
    const fs::path    kill_file = m_output_dir / "local-switch" / "KILL";
    const std::string kill_file_name = kill_file.generic_string();
    const fs::path    global_kill_file = m_output_dir / "global-switch" / "KILL";
    const std::string global_kill_file_name = global_kill_file.generic_string();

    fs::create_directories(kill_file.parent_path());
    std::ofstream{kill_file} << "   &-a\n";

    NewsgroupData newsgroup{};
    g_newsgroup_ptr = &newsgroup;
    set_option(OI_BACKGROUND_THREADING, "yes");

    m_env.expect_env_repeatedly("KILLLOCAL", kill_file_name.c_str());
    m_env.expect_env_repeatedly("KILLGLOBAL", global_kill_file_name.c_str());
    g_kill.open(KF_LOCAL);

    testing::internal::CaptureStdout();
    g_kill.kill_unwanted(ArticleNum{1}, "", true);
    (void) testing::internal::GetCapturedStdout();

    EXPECT_EQ("no", option_value(OI_BACKGROUND_THREADING));
}

TEST_F(KillFileEditTest, rewriteGlobalThreadKillFileWritesThreadCommand)
{
    const fs::path    kill_file = m_output_dir / "global-thread" / "KILLTHREADS";
    const std::string kill_file_name = kill_file.generic_string();
    const long        day_num = static_cast<long>(std::time(nullptr)) / 86400 - 10490;

    fs::create_directories(kill_file.parent_path());
    std::ofstream{kill_file} << "<case@example.com> + " << day_num << "\n";

    delete g_msg_id_hash;
    g_msg_id_hash = nullptr;

    m_env.expect_env_repeatedly("KILLTHREADS", kill_file_name.c_str());
    g_kill_store.init();
    g_kill_store.change_thread_cnt = 1;
    g_kill_store.state |= KFS_THREAD_CHANGES;

    g_kill_store.update_thread_kill_file();

    EXPECT_EQ("<case@example.com> + " + std::to_string(day_num) + "\n", file_contents(kill_file));
}

TEST_F(KillFileEditTest, defaultThreadKillFileUsesTrnDirectory)
{
    using ::testing::Return;
    using ::testing::StrEq;

    const fs::path kill_file = m_output_dir / "trn" / "Kill" / "Threads";
    const long     day_num = static_cast<long>(std::time(nullptr)) / 86400 - 10490;

    g_trn_dir = (m_output_dir / "trn").generic_string();
    EXPECT_CALL(m_env.getter, Call(StrEq("KILLTHREADS"))).WillRepeatedly(Return(nullptr));
    g_kill_store.init();

    Article *article = g_cache.ptr(ArticleNum{1});
    article->m_msg_id = "<case@example.com>";
    article->m_flags = AF_EXISTS;
    article->m_auto_flags = AUTO_SEL_THD;
    g_msg_id_hash->store(article->msg_id_view(), {reinterpret_cast<char *>(article), 0});
    g_kill_store.change_thread_cnt = 1;
    g_kill_store.state |= KFS_THREAD_CHANGES;

    g_kill_store.update_thread_kill_file();

    EXPECT_EQ("<case@example.com> + " + std::to_string(day_num) + "\n", file_contents(kill_file));
}

TEST_F(KillFileEditTest, rewriteGlobalThreadKillFileAllowsTrailingAgeText)
{
    const fs::path    kill_file = m_output_dir / "global-thread-age-text" / "KILLTHREADS";
    const std::string kill_file_name = kill_file.generic_string();
    const long        day_num = static_cast<long>(std::time(nullptr)) / 86400 - 10490;

    fs::create_directories(kill_file.parent_path());
    std::ofstream{kill_file} << "<case@example.com> + " << day_num << "junk\n";

    delete g_msg_id_hash;
    g_msg_id_hash = nullptr;

    m_env.expect_env_repeatedly("KILLTHREADS", kill_file_name.c_str());
    g_kill_store.init();
    g_kill_store.change_thread_cnt = 1;
    g_kill_store.state |= KFS_THREAD_CHANGES;

    g_kill_store.update_thread_kill_file();

    EXPECT_EQ("<case@example.com> + " + std::to_string(day_num) + "\n", file_contents(kill_file));
}
