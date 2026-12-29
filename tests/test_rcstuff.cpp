// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/rcstuff.h>
//
#include <support/MockNNTPConnection.h>
#include <tests/test_config.h>

#include <config/file_access.h>
#include <config/terminal_mode.h>
#include <trn/datasrc.h>
#include <trn/final.h>
#include <trn/hash.h>
#include <trn/init.h>
#include <trn/intrp.h>
#include <trn/last.h>
#include <trn/ngdata.h>
#include <trn/rt-page.h>
#include <trn/rt-select.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <util/env.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace
{

namespace fs = std::filesystem;

void drain_macro_buffer()
{
    while (macro_pending())
    {
        (void) read_tty_char();
    }
}

std::vector<std::string> read_lines(const fs::path &path)
{
    std::ifstream            input{path};
    std::vector<std::string> lines;
    std::string              line;
    while (std::getline(input, line))
    {
        lines.push_back(line);
    }
    return lines;
}

std::string unsubscribed_newsrc_line(std::string_view group_name, std::string_view suffix = {})
{
    std::string line{group_name};
    line.push_back(UNSUBSCRIBED_CHAR);
    line.append(suffix);
    return line;
}

std::vector<std::string> ordered_newsgroup_names()
{
    std::vector<std::string> names;
    for (NewsgroupData *group : g_ng_order.order)
    {
        names.emplace_back(group->rc_name());
    }
    return names;
}

class NewsrcRotationTest : public testing::Test
{
protected:
    void SetUp() override
    {
        m_old_newsgroup_data = std::move(g_newsgroup_data);
        m_old_newsgroup_order = std::move(g_ng_order.order);
        m_old_newsgroup_count = g_newsgroup_count;
        m_old_newsgroup_to_read = g_newsgroup_to_read;
        m_old_first_newsgroup = g_ng_order.first_newsgroup;
        m_old_last_newsgroup = g_ng_order.last_newsgroup;
        m_old_newsgroup_ptr = g_newsgroup_ptr;
        m_old_current_newsgroup = g_current_newsgroup;
        m_old_recent_newsgroup = g_recent_newsgroup;
        m_old_start_here = g_start_here;
        m_old_sel_page_np = g_sel_page.page_ngd;
        m_old_sel_next_np = g_sel_page.next_ngd;
        m_old_ng_go_newsgroup_ptr = g_ng_go_newsgroup_ptr;
        m_old_multirc = g_multirc;
        m_saved_multircs.swap(g_multircs);
        m_old_data_source = g_data_source;
        m_saved_data_sources.swap(g_data_sources);
        m_old_trn_access_text = g_trn_access_text;
        m_old_use_newsrc_selector = g_use_newsrc_selector;
        m_old_nntp_link = g_nntp.link;
        m_old_newsrc_hash = g_newsrc_hash;
        m_old_sel_sort = g_sel.sort;
        m_old_sel_newsgroup_sort = g_sel.newsgroup_sort;
        m_old_sel_direction = g_sel.direction;
        m_old_add_new_by_default = g_add_new_by_default;
        m_old_append_unsub = g_append_unsub;
        m_old_fuzzy_get = g_fuzzy_get;
        m_old_novice_delays = g_novice_delays;
        m_old_verbose = g_verbose;
        m_old_verify = g_verify;
        m_old_pid = g_our_pid;
        m_old_local_host = g_local_host;
        m_old_last_newsgroup_name = g_last_run.newsgroup_name;
        m_old_lib = g_lib;
        m_old_last_new_time = g_last_run.new_time;
        m_old_last_active_size = g_last_run.active_size;
        m_old_last_extra_num = g_last_run.extra_num;
        m_old_general_mode = g_general_mode;
        m_old_mode = g_mode;
        m_old_check_flag = g_check_flag;
        m_old_int_count = g_int_count;
        m_old_erase_screen = g_erase_screen;
        m_old_tc_lines = g_tc_LINES;
        m_old_tc_cols = g_tc_COLS;
        m_old_tc_cr = g_tc_CR;
        m_old_tc_ce = g_tc_CE;
        m_old_tc_so = g_tc_SO;
        m_old_tc_se = g_tc_SE;
        m_old_tc_am = g_tc_AM;

        const testing::TestInfo *test_info = testing::UnitTest::GetInstance()->current_test_info();
        m_output_dir = fs::path{TRN_TEST_TMP_DIR} / test_info->test_suite_name() / test_info->name();

        std::error_code error;
        fs::remove_all(m_output_dir, error);
        ASSERT_FALSE(error) << error.message();
        fs::create_directories(m_output_dir, error);
        ASSERT_FALSE(error) << error.message();

        g_sel.sort = SS_NATURAL;
        g_sel.newsgroup_sort = SS_NATURAL;
        g_sel.direction = 1;
        g_newsgroup_data.clear();
        g_ng_order.clear();
        g_newsgroup_count = NewsgroupNum{};
        g_newsgroup_to_read = NewsgroupNum{};
        g_newsgroup_ptr = nullptr;
        g_current_newsgroup = nullptr;
        g_recent_newsgroup = nullptr;
        g_start_here = nullptr;
        g_sel_page.page_ngd = nullptr;
        g_sel_page.next_ngd = nullptr;
        g_ng_go_newsgroup_ptr = nullptr;
        g_multirc = nullptr;
        g_multircs.clear();
        g_data_sources.clear();
        g_trn_access_text.clear();
        g_use_newsrc_selector = false;
        g_data_source = nullptr;
        g_nntp.gets_clear_buffer();
        g_newsrc_hash = nullptr;
        g_check_flag = false;
        g_add_new_by_default = ADDNEW_ASK;
        g_append_unsub = false;
        g_fuzzy_get = false;
        g_novice_delays = false;
        g_verbose = true;
        g_verify = false;
        g_our_pid = 2468;
        g_local_host = "test-host";
        g_last_run.newsgroup_name.clear();
        g_last_run.new_time = 0;
        g_last_run.active_size = 0;
        g_last_run.extra_num = 0;
        g_general_mode = GM_READ;
        g_mode = MM_NONE;
        g_int_count = 0;
        g_erase_screen = false;
        g_tc_LINES = 200;
        g_tc_COLS = 200;
        g_tc_CR = "";
        g_tc_CE = "";
        g_tc_SO = m_empty_tc_so;
        g_tc_SE = m_empty_tc_se;
        g_tc_AM = false;
    }

    void TearDown() override
    {
        if (g_multirc != nullptr && g_multirc != m_old_multirc)
        {
            unuse_multirc(g_multirc);
        }
        m_data_source.close();
        if (g_newsrc_hash != nullptr && g_newsrc_hash != m_old_newsrc_hash)
        {
            delete g_newsrc_hash;
            g_newsrc_hash = nullptr;
        }
        drain_macro_buffer();

        std::error_code error;
        fs::remove_all(m_output_dir, error);

        g_newsgroup_data = std::move(m_old_newsgroup_data);
        g_ng_order.order = std::move(m_old_newsgroup_order);
        g_newsgroup_count = m_old_newsgroup_count;
        g_newsgroup_to_read = m_old_newsgroup_to_read;
        g_ng_order.first_newsgroup = m_old_first_newsgroup;
        g_ng_order.last_newsgroup = m_old_last_newsgroup;
        g_newsgroup_ptr = m_old_newsgroup_ptr;
        g_current_newsgroup = m_old_current_newsgroup;
        g_recent_newsgroup = m_old_recent_newsgroup;
        g_start_here = m_old_start_here;
        g_sel_page.page_ngd = m_old_sel_page_np;
        g_sel_page.next_ngd = m_old_sel_next_np;
        g_ng_go_newsgroup_ptr = m_old_ng_go_newsgroup_ptr;
        g_multirc = m_old_multirc;
        g_multircs.clear();
        m_saved_multircs.swap(g_multircs);
        g_data_sources.clear();
        m_saved_data_sources.swap(g_data_sources);
        g_trn_access_text = m_old_trn_access_text;
        g_use_newsrc_selector = m_old_use_newsrc_selector;
        g_data_source = m_old_data_source;
        g_nntp.link = m_old_nntp_link;
        g_nntp.gets_clear_buffer();
        g_newsrc_hash = m_old_newsrc_hash;
        g_sel.sort = m_old_sel_sort;
        g_sel.newsgroup_sort = m_old_sel_newsgroup_sort;
        g_sel.direction = m_old_sel_direction;
        g_add_new_by_default = m_old_add_new_by_default;
        g_append_unsub = m_old_append_unsub;
        g_fuzzy_get = m_old_fuzzy_get;
        g_novice_delays = m_old_novice_delays;
        g_verbose = m_old_verbose;
        g_verify = m_old_verify;
        g_our_pid = m_old_pid;
        g_local_host = m_old_local_host;
        g_last_run.newsgroup_name = m_old_last_newsgroup_name;
        g_lib = m_old_lib;
        g_last_run.new_time = m_old_last_new_time;
        g_last_run.active_size = m_old_last_active_size;
        g_last_run.extra_num = m_old_last_extra_num;
        g_general_mode = m_old_general_mode;
        g_mode = m_old_mode;
        g_check_flag = m_old_check_flag;
        g_int_count = m_old_int_count;
        g_erase_screen = m_old_erase_screen;
        g_tc_LINES = m_old_tc_lines;
        g_tc_COLS = m_old_tc_cols;
        g_tc_CR = m_old_tc_cr;
        g_tc_CE = m_old_tc_ce;
        g_tc_SO = m_old_tc_so;
        g_tc_SE = m_old_tc_se;
        g_tc_AM = m_old_tc_am;
    }

    Newsrc make_newsrc()
    {
        Newsrc newsrc{};
        newsrc.data_source = &m_data_source;
        newsrc.name = m_output_dir / "newsrc";
        newsrc.old_name = m_output_dir / "old-newsrc";
        newsrc.new_name = m_output_dir / "new-newsrc";
        newsrc.info_name = m_output_dir / "newsrc.info";
        newsrc.flags = RF_ACTIVE | RF_RC_CHANGED;
        return newsrc;
    }

    void add_newsgroup(Newsrc &newsrc, std::string line)
    {
        NewsgroupData &group = g_newsgroup_data.emplace_back();
        group.m_rc = &newsrc;
        group.m_rc_line = std::move(line);
        const std::size_t delimiter = group.m_rc_line.find_first_of(":!");
        if (delimiter != std::string::npos)
        {
            group.m_num_offset = static_cast<int>(delimiter + 1);
            group.m_subscribe_char = group.m_rc_line[delimiter];
        }
        g_ng_order.append(&group);
        g_newsgroup_count = NewsgroupNum{static_cast<long>(g_newsgroup_data.size())};
    }

    fs::path                     m_output_dir;
    DataSource                   m_data_source{};
    std::vector<NewsgroupData>   m_old_newsgroup_data;
    std::vector<NewsgroupData *> m_old_newsgroup_order;
    NewsgroupNum                 m_old_newsgroup_count{};
    NewsgroupNum                 m_old_newsgroup_to_read{};
    NewsgroupData               *m_old_first_newsgroup{};
    NewsgroupData               *m_old_last_newsgroup{};
    NewsgroupData               *m_old_newsgroup_ptr{};
    NewsgroupData               *m_old_current_newsgroup{};
    NewsgroupData               *m_old_recent_newsgroup{};
    NewsgroupData               *m_old_start_here{};
    NewsgroupData               *m_old_sel_page_np{};
    NewsgroupData               *m_old_sel_next_np{};
    NewsgroupData               *m_old_ng_go_newsgroup_ptr{};
    Multirc                     *m_old_multirc{};
    std::vector<Multirc>         m_saved_multircs;
    DataSource                  *m_old_data_source{};
    std::vector<DataSource>      m_saved_data_sources;
    std::string                  m_old_trn_access_text;
    bool                         m_old_use_newsrc_selector{};
    NNTPLink                     m_old_nntp_link{};
    HashTable                   *m_old_newsrc_hash{};
    SelectionSortMode            m_old_sel_sort{};
    SelectionSortMode            m_old_sel_newsgroup_sort{};
    int                          m_old_sel_direction{};
    AddNewType                   m_old_add_new_by_default{};
    bool                         m_old_append_unsub{};
    bool                         m_old_fuzzy_get{};
    bool                         m_old_novice_delays{};
    bool                         m_old_verbose{};
    bool                         m_old_verify{};
    long                         m_old_pid{};
    std::string                  m_old_local_host;
    std::string                  m_old_last_newsgroup_name;
    std::string                  m_old_lib;
    long                         m_old_last_new_time{};
    long                         m_old_last_active_size{};
    long                         m_old_last_extra_num{};
    GeneralMode                  m_old_general_mode{};
    MinorMode                    m_old_mode{};
    bool                         m_old_check_flag{};
    char                         m_old_int_count{};
    bool                         m_old_erase_screen{};
    int                          m_old_tc_lines{};
    int                          m_old_tc_cols{};
    std::string_view                                         m_old_tc_cr;
    std::string_view                                         m_old_tc_ce;
    std::string_view             m_old_tc_so;
    std::string_view             m_old_tc_se;
    bool                         m_old_tc_am{};
    char                         m_empty_tc_so[1]{};
    char                         m_empty_tc_se[1]{};
    std::shared_ptr<testing::StrictMock<MockNNTPConnection>> m_connection;
};

class CheckpointWriteNewsrcTest : public NewsrcRotationTest
{
protected:
    void SetUp() override
    {
        NewsrcRotationTest::SetUp();
        g_newsgroup_name = "comp.current";
        m_data_source.m_last_new_group = 111;
        m_data_source.m_act_sf.m_recent_cnt = 222;
        m_data_source.m_desc_sf.m_recent_cnt = 333;
        m_rc = make_newsrc();
        m_rc.flags = RF_ACTIVE;
        m_multirc.m_first = &m_rc;
        std::ofstream{m_rc.name} << "comp.kept: 1\n";
    }

    void TearDown() override
    {
        g_newsgroup_name = std::move(m_saved_group);
        NewsrcRotationTest::TearDown();
    }

    Newsrc  m_rc{};
    Multirc m_multirc{};

private:
    std::string m_saved_group{g_newsgroup_name};
};

} // namespace

TEST_F(CheckpointWriteNewsrcTest, activeUnchangedNewsrcStillSavesItsCheckpoint)
{
    ASSERT_TRUE(write_newsrcs(&m_multirc));

    EXPECT_EQ((std::vector<std::string>{"Last-Group: comp.current", "New-Group-State: 111,222,333"}),
              read_lines(m_rc.info_name));
    EXPECT_EQ((std::vector<std::string>{"comp.kept: 1"}), read_lines(m_rc.name));
}

TEST_F(CheckpointWriteNewsrcTest, inactiveNewsrcDoesNotSaveItsCheckpoint)
{
    m_rc.flags = RF_NONE;

    ASSERT_TRUE(write_newsrcs(&m_multirc));

    EXPECT_FALSE(fs::exists(m_rc.info_name));
    EXPECT_EQ((std::vector<std::string>{"comp.kept: 1"}), read_lines(m_rc.name));
}

TEST_F(CheckpointWriteNewsrcTest, unavailableCheckpointOutputDoesNotPreventSubscriptionSaving)
{
    m_rc.info_name = m_output_dir / "missing" / "newsrc.info";
    m_rc.flags |= RF_RC_CHANGED;
    add_newsgroup(m_rc, "comp.changed: 1-3");

    ASSERT_TRUE(write_newsrcs(&m_multirc));

    EXPECT_FALSE(fs::exists(m_rc.info_name));
    EXPECT_EQ((std::vector<std::string>{"comp.changed: 1-3"}), read_lines(m_rc.name));
}

TEST_F(CheckpointWriteNewsrcTest, failedReplacementKeepsTheOriginalSubscriptionFileDirty)
{
    m_rc.mark_changed();
    std::ofstream staged{m_rc.new_name};
    staged.close();
    ASSERT_TRUE(staged);
    ASSERT_TRUE(fs::remove(m_rc.new_name));

    const bool published = m_rc.commit_staged_write();

    EXPECT_FALSE(published);
    EXPECT_NE(RF_NONE, m_rc.flags & RF_RC_CHANGED);
    EXPECT_EQ(std::vector<std::string>{"comp.kept: 1"}, read_lines(m_rc.name));
}

TEST_F(NewsrcRotationTest, writeNewsrcsReplacesNewsrcWithNewFile)
{
    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;
    add_newsgroup(newsrc, "comp.lang.apl: 1-3");
    std::ofstream{newsrc.name} << "old contents\n";

    ASSERT_TRUE(write_newsrcs(&multirc));

    EXPECT_EQ((std::vector<std::string>{"comp.lang.apl: 1-3"}), read_lines(newsrc.name));
    EXPECT_FALSE(fs::exists(newsrc.new_name));
}

TEST_F(NewsrcRotationTest, writeNewsrcsConvertsUnthreadedMarkerOnlyInOutput)
{
    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;
    add_newsgroup(newsrc, "comp.lang.apl: 1-3");
    NewsgroupData &group = *g_ng_order.order[0];
    group.m_flags |= NF_UNTHREADED;
    std::ofstream{newsrc.name} << "old contents\n";

    ASSERT_TRUE(write_newsrcs(&multirc));

    EXPECT_EQ((std::vector<std::string>{"comp.lang.apl: 0-3"}), read_lines(newsrc.name));
    EXPECT_EQ('\0', group.m_rc_line[static_cast<std::size_t>(group.m_num_offset - 1)]);
    group.show_subscribe_char();
    EXPECT_EQ("comp.lang.apl: 1-3", group.m_rc_line);
}

TEST_F(NewsrcRotationTest, getOldNewsrcsRestoresBackupFile)
{
    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;
    std::ofstream{newsrc.name} << "current contents\n";
    std::ofstream{newsrc.old_name} << "old contents\n";
    std::ofstream{newsrc.new_name} << "temporary contents\n";

    get_old_newsrcs(&multirc);

    EXPECT_EQ((std::vector<std::string>{"old contents"}), read_lines(newsrc.name));
    EXPECT_EQ((std::vector<std::string>{"current contents"}), read_lines(newsrc.new_name));
    EXPECT_FALSE(fs::exists(newsrc.old_name));
    EXPECT_EQ(RF_ACTIVE, newsrc.flags);
}

TEST_F(NewsrcRotationTest, missingBackupRetainsPendingChanges)
{
    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;
    std::ofstream{newsrc.name} << "current contents\n";

    get_old_newsrcs(&multirc);

    EXPECT_EQ(RF_ACTIVE | RF_RC_CHANGED, newsrc.flags);
    EXPECT_EQ((std::vector<std::string>{"current contents"}), read_lines(newsrc.new_name));
    EXPECT_FALSE(fs::exists(newsrc.name));
}

TEST_F(NewsrcRotationTest, aFailedBackupCopyPreservesTheExistingBackup)
{
    const Newsrc newsrc = make_newsrc();
    std::ofstream{newsrc.old_name} << "comp.lang.apl: 1\n";

    const bool copied = newsrc.refresh_backup();

    EXPECT_FALSE(copied);
    EXPECT_EQ((std::vector<std::string>{"comp.lang.apl: 1"}), read_lines(newsrc.old_name));
}

TEST_F(NewsrcRotationTest, useMultircRefreshesBackupFile)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "comp.lang.apl 0000000003 0000000001 y\n";
    m_data_source.m_news_id = active_path.generic_string();

    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;
    newsrc.flags = RF_NONE;
    std::ofstream{newsrc.name} << "comp.lang.apl: 1\n";
    std::ofstream{newsrc.old_name} << "stale backup\n";

    ASSERT_TRUE(multirc.use_multirc());
    const fs::path lock_path{newsrc.lock_name};

    EXPECT_EQ(fs::path{newsrc.name.generic_string() + ".LOCK"}, newsrc.lock_name);
    EXPECT_EQ(fs::path{newsrc.name.generic_string() + ".info"}, newsrc.info_name);
    EXPECT_TRUE(fs::exists(lock_path));
    EXPECT_EQ((std::vector<std::string>{"comp.lang.apl: 1"}), read_lines(newsrc.old_name));
    unuse_multirc(&multirc);
    EXPECT_FALSE(fs::exists(lock_path));
}

#ifndef _WIN32
TEST_F(NewsrcRotationTest, useMultircDoesNotCreateTheMissingTargetOfAnExistingNewsrc)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "comp.lang.apl 0000000003 0000000001 y\n";
    m_data_source.m_news_id = active_path.generic_string();
    Newsrc newsrc = make_newsrc();
    newsrc.flags = RF_NONE;
    Multirc multirc{};
    multirc.m_first = &newsrc;
    const fs::path missing = m_output_dir / "missing-target";
    fs::create_symlink(missing, newsrc.name);
    g_pushback.push('\n');

    const bool opened = multirc.use_multirc();

    EXPECT_FALSE(opened);
    EXPECT_FALSE(fs::exists(missing));

    if (opened)
    {
        unuse_multirc(&multirc);
    }
}
#endif

TEST_F(NewsrcRotationTest, useMultircRejectsLockHeldByThisProcess)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "comp.lang.apl 0000000003 0000000001 y\n";
    m_data_source.m_news_id = active_path.generic_string();

    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;
    newsrc.flags = RF_NONE;
    std::ofstream{newsrc.name} << "comp.lang.apl: 1\n";
    const fs::path lock_path{newsrc.name.generic_string() + ".LOCK"};
    std::ofstream{lock_path} << "  " << g_our_pid << "  \n" << g_local_host << '\n';

    g_pushback.push('\n');
    testing::internal::CaptureStdout();
    const bool        opened = multirc.use_multirc();
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_FALSE(opened);
    EXPECT_FALSE(fs::exists(lock_path));
    EXPECT_NE(std::string::npos, output.find("locked by process 2468 on host test-host.\n"));
    EXPECT_NE(std::string::npos, output.find("Hey, that *my* pid!"));
}

TEST_F(NewsrcRotationTest, foreignLockStopsActivationAndKeepsTheLockFile)
{
    Newsrc newsrc = make_newsrc();
    newsrc.flags = RF_NONE;
    Multirc catalog{};
    catalog.m_first = &newsrc;
    const fs::path lock_path{newsrc.name.generic_string() + ".LOCK"};
    std::ofstream{lock_path} << "9100\nforeign-host\n";

    EXPECT_EXIT(
        {
            g_bizarre = false;
            g_tmp_dir = m_output_dir.generic_string();
            g_head_name.clear();
            catalog.use_multirc();
        },
        testing::ExitedWithCode(0), ".*");

    EXPECT_EQ((std::vector<std::string>{"9100", "foreign-host"}), read_lines(lock_path));
    EXPECT_FALSE(fs::exists(newsrc.name));
}

TEST_F(NewsrcRotationTest, competingClaimsKeepTheWinningOwner)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "comp.lang.apl 0000000003 0000000001 y\n";
    m_data_source.m_news_id = active_path.generic_string();
    Newsrc newsrc = make_newsrc();
    newsrc.flags = RF_NONE;
    Multirc catalog{};
    catalog.m_first = &newsrc;
    std::ofstream{newsrc.name} << "comp.lang.apl: 1\n";
    const std::string lock_path = newsrc.name.generic_string() + ".LOCK";

    EXPECT_EXIT(
        {
            g_bizarre = false;
            g_tmp_dir = m_output_dir.generic_string();
            g_head_name.clear();
            g_pushback.push('\n');
            std::promise<void>              start;
            std::future<void>               ready = start.get_future();
            std::future<WriteNewFileResult> peer =
                std::async(std::launch::async,
                           [&]
                           {
                               ready.wait();
                               return write_new_file(lock_path.c_str(), "9100\nforeign-host\n");
                           });

            start.set_value();
            const bool               opened = catalog.use_multirc();
            const WriteNewFileResult expected = opened ? WriteNewFileResult::EXISTS : WriteNewFileResult::WRITTEN;
            std::exit(peer.get() == expected ? 0 : 2);
        },
        testing::ExitedWithCode(0), ".*");

    EXPECT_THAT(read_lines(lock_path), testing::AnyOf(testing::ElementsAre(std::to_string(g_our_pid), g_local_host),
                                                      testing::ElementsAre("9100", "foreign-host")));
}

TEST_F(NewsrcRotationTest, invalidPidKeepsTheLockFile)
{
    Newsrc newsrc = make_newsrc();
    newsrc.flags = RF_NONE;
    Multirc catalog{};
    catalog.m_first = &newsrc;
    const fs::path lock_path{newsrc.name.generic_string() + ".LOCK"};
    std::ofstream{lock_path} << g_our_pid << "junk\n" << g_local_host << '\n';
    g_pushback.push('\n');

    const bool opened = catalog.use_multirc();

    EXPECT_FALSE(opened);
    EXPECT_EQ((std::vector<std::string>{std::to_string(g_our_pid) + "junk", g_local_host}), read_lines(lock_path));
}

TEST_F(NewsrcRotationTest, backupFailureStopsActivationBeforeTheNextNewsrc)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "comp.lang.apl 0000000003 0000000001 y\n";
    m_data_source.m_news_id = active_path.generic_string();
    Newsrc first = make_newsrc();
    first.flags = RF_NONE;
    Newsrc next = make_newsrc();
    next.name = m_output_dir / "next.newsrc";
    next.flags = RF_NONE;
    first.next = &next;
    Multirc catalog{};
    catalog.m_first = &first;
    std::ofstream{first.name} << "comp.lang.apl: 1\n";
    ASSERT_TRUE(fs::create_directory(first.old_name));
    std::ofstream{first.old_name / "keep"} << "block replacement";

    EXPECT_EXIT(
        {
            g_bizarre = false;
            g_tmp_dir = m_output_dir.generic_string();
            g_head_name.clear();
            catalog.use_multirc();
        },
        testing::ExitedWithCode(1), "Can't copy backup");

    EXPECT_EQ((std::vector<std::string>{"comp.lang.apl: 1"}), read_lines(first.name));
    EXPECT_FALSE(fs::exists(first.name.generic_string() + ".LOCK"));
    EXPECT_FALSE(fs::exists(next.name));
}

TEST_F(NewsrcRotationTest, useMultircReadsLongOptionsLine)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path};
    m_data_source.m_news_id = active_path.generic_string();

    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;
    newsrc.flags = RF_NONE;
    const std::string options_line = "options " + std::string(LINE_BUF_LEN * 2, 'x');
    std::ofstream{newsrc.name} << options_line << '\n';

    ASSERT_TRUE(multirc.use_multirc());

    ASSERT_EQ(1, g_ng_order.order.size());
    EXPECT_EQ(options_line, g_ng_order.order[0]->m_rc_line);
    EXPECT_EQ(TR_JUNK, g_ng_order.order[0]->m_to_read);
    unuse_multirc(&multirc);
}

TEST_F(NewsrcRotationTest, useMultircRepairsMissingNewsrcDelimiter)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "comp.lang.apl 0000000003 0000000001 y\n";
    m_data_source.m_news_id = active_path.generic_string();

    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;
    newsrc.flags = RF_NONE;
    std::ofstream{newsrc.name} << "comp.lang.apl\n";

    ASSERT_TRUE(multirc.use_multirc());

    ASSERT_EQ(1, g_ng_order.order.size());
    NewsgroupData *group = g_ng_order.order[0];
    EXPECT_EQ("comp.lang.apl", group->rc_name());
    EXPECT_EQ(':', group->m_subscribe_char);
    EXPECT_EQ(static_cast<int>(std::string_view{"comp.lang.apl"}.size() + 1), group->m_num_offset);
    group->show_subscribe_char();
    EXPECT_EQ("comp.lang.apl: ", group->m_rc_line);
    group->hide_subscribe_char();
    unuse_multirc(&multirc);
}

TEST_F(NewsrcRotationTest, useMultircDetectsUnthreadedNewsrcLine)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "comp.lang.apl 0000000003 0000000001 y\n";
    m_data_source.m_news_id = active_path.generic_string();

    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;
    newsrc.flags = RF_NONE;
    std::ofstream{newsrc.name} << "comp.lang.apl: 0\n";

    ASSERT_TRUE(multirc.use_multirc());

    ASSERT_EQ(1, g_ng_order.order.size());
    NewsgroupData *group = g_ng_order.order[0];
    EXPECT_EQ(NF_UNTHREADED, group->m_flags & NF_UNTHREADED);
    EXPECT_EQ(':', group->m_subscribe_char);
    group->show_subscribe_char();
    EXPECT_EQ("comp.lang.apl: 1", group->m_rc_line);
    group->hide_subscribe_char();
    unuse_multirc(&multirc);
}

TEST_F(NewsrcRotationTest, useMultircRestoresStateFromInfoFile)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "comp.lang.apl 0000000003 0000000001 y\n";
    m_data_source.m_news_id = active_path.generic_string();

    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;
    newsrc.flags = RF_NONE;
    std::ofstream{newsrc.name} << "comp.lang.apl: 1\n";
    std::ofstream{newsrc.info_name} << "Last-Group: comp.lang.apl\n"
                                    << "New-Group-State: 111,222,333\n";

    ASSERT_TRUE(multirc.use_multirc());

    EXPECT_EQ("comp.lang.apl", g_last_run.newsgroup_name);
    EXPECT_EQ(111L, m_data_source.m_last_new_group);
    EXPECT_EQ(222L, m_data_source.m_act_sf.m_recent_cnt);
    EXPECT_EQ(333L, m_data_source.m_desc_sf.m_recent_cnt);
    unuse_multirc(&multirc);
}

TEST_F(NewsrcRotationTest, abandonNewsgroupRestoresMatchingOldNewsrcLine)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "comp.lang.apl 0000000099 0000000001 y\n";
    ASSERT_EQ(1, m_data_source.m_act_sf.open(active_path, "", ""));

    Newsrc            newsrc = make_newsrc();
    const std::string group_name{"comp.lang.apl"};
    std::ofstream{newsrc.old_name} << "comp.lang.apl.extra: 1\n"
                                   << "comp.lang.apl: 2-9\n";

    NewsgroupData group{};
    group.m_rc = &newsrc;
    group.m_rc_line = group_name + ": 99";
    group.m_num_offset = static_cast<int>(group_name.size() + 1);
    group.m_subscribe_char = ':';
    group.m_abs_first = ArticleNum{42};

    group.abandon_newsgroup();

    group.show_subscribe_char();
    EXPECT_EQ("comp.lang.apl: 2-9", group.m_rc_line);
    EXPECT_EQ(':', group.m_subscribe_char);
    EXPECT_EQ(ArticleNum{42}, group.m_abs_first);
}

TEST_F(NewsrcRotationTest, relocateNewsgroupMovesToPromptedNumber)
{
    Newsrc newsrc = make_newsrc();
    g_newsgroup_data.reserve(3);
    g_ng_order.order.reserve(3);
    add_newsgroup(newsrc, "comp.lang.apl: 1-3");
    add_newsgroup(newsrc, "comp.lang.c++: 1-2");
    add_newsgroup(newsrc, "comp.lang.python: 1");
    NewsgroupData *group = g_ng_order.order[2];

    push_string("0junk\n", 0200);
    testing::internal::CaptureStdout();
    const bool        relocated = group->relocate_newsgroup(NewsgroupNum{-1});
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_TRUE(relocated);
    EXPECT_THAT(ordered_newsgroup_names(), testing::ElementsAre("comp.lang.python", "comp.lang.apl", "comp.lang.c++"));
    EXPECT_NE(std::string::npos, output.find("\nPut newsgroup where? [$^.Lq] 0"));
}

TEST_F(NewsrcRotationTest, relocateNewsgroupMovesAfterNamedGroup)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path};
    m_data_source.m_news_id = active_path.generic_string();

    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;
    newsrc.flags = RF_NONE;
    std::ofstream{newsrc.name} << "comp.lang.apl: 1-3\n"
                               << "comp.lang.c++: 1-2\n"
                               << "comp.lang.python: 1\n";
    ASSERT_TRUE(multirc.use_multirc());

    NewsgroupData *group = g_ng_order.order[0];
    push_string("+comp.lang.c++\n", 0200);
    testing::internal::CaptureStdout();
    const bool        relocated = group->relocate_newsgroup(NewsgroupNum{-1});
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_TRUE(relocated);
    EXPECT_THAT(ordered_newsgroup_names(), testing::ElementsAre("comp.lang.c++", "comp.lang.apl", "comp.lang.python"));
    EXPECT_NE(std::string::npos, output.find("\nPut newsgroup where? [$^.Lq] +comp.lang.c++"));
    unuse_multirc(&multirc);
}

TEST_F(NewsrcRotationTest, rcstuffInitCreatesCompanionPathsFromNewsrcName)
{
    const fs::path newsrc_path = m_output_dir / "custom.newsrc";
    g_use_newsrc_selector = true;
    g_data_sources.emplace_back();
    DataSource &source = g_data_sources.back();
    source.m_name = "default";
    g_trn_access_text = "[Group 1]\n"
                        "ID = default\n"
                        "Newsrc = " +
                        newsrc_path.generic_string() + "\n";

    ASSERT_TRUE(rcstuff_init());

    Multirc *multirc = multirc_ptr(1);
    ASSERT_NE(nullptr, multirc);
    ASSERT_NE(nullptr, multirc->m_first);
    EXPECT_EQ(newsrc_path, multirc->m_first->name);
    EXPECT_EQ(fs::path{newsrc_path.generic_string() + ".old"}, multirc->m_first->old_name);
    EXPECT_EQ(fs::path{newsrc_path.generic_string() + ".new"}, multirc->m_first->new_name);
}

TEST_F(NewsrcRotationTest, rcstuffInitParsesTolerantGroupIndex)
{
    const fs::path newsrc_path = m_output_dir / "custom.newsrc";
    g_use_newsrc_selector = true;
    g_data_sources.emplace_back();
    DataSource &source = g_data_sources.back();
    source.m_name = "default";
    g_trn_access_text = "[Group  2junk]\n"
                        "ID = default\n"
                        "Newsrc = " +
                        newsrc_path.generic_string() + "\n";

    ASSERT_TRUE(rcstuff_init());

    Multirc *multirc = multirc_ptr(2);
    ASSERT_NE(nullptr, multirc);
    ASSERT_NE(nullptr, multirc->m_first);
    EXPECT_EQ(newsrc_path, multirc->m_first->name);
}

TEST_F(NewsrcRotationTest, useMultircCreatesNewsrcFromRemoteSubscriptions)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "215 0000000001 0000000001 y\n"
                                  "comp.lang.apl 0000000042 0000000007 y\n"
                                  "comp.lang.c++ 0000000200 0000000100 y\n";
    ASSERT_EQ(1, m_data_source.m_act_sf.open(active_path, "", ""));

    m_connection = std::make_shared<testing::StrictMock<MockNNTPConnection>>();
    m_data_source.m_flags = DF_REMOTE | DF_OPEN;
    m_data_source.m_nntp_link.connection = m_connection;
    m_data_source.m_nntp_link.flags = NNTP_NEW_CMD_OK;

    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;

    testing::InSequence sequence;
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("LIST SUBSCRIPTIONS"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_))
        .WillOnce(testing::Return("215 subscriptions follow"))
        .WillOnce(testing::Return("comp.lang.apl:"))
        .WillOnce(testing::Return(unsubscribed_newsrc_line("comp.lang.c++")))
        .WillOnce(testing::Return("."));
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("QUIT"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_)).WillOnce(testing::Return("205 closing"));

    ASSERT_TRUE(multirc.use_multirc());

    EXPECT_EQ((std::vector<std::string>{"comp.lang.apl: 1-6", unsubscribed_newsrc_line("comp.lang.c++")}),
              read_lines(newsrc.name));
    unuse_multirc(&multirc);
}

TEST_F(NewsrcRotationTest, useMultircIgnoresDefaultSubscriptionsFileWhenDisabled)
{
    const fs::path active_path = m_output_dir / "active";
    const fs::path subscriptions_path = m_output_dir / "subscriptions";
    std::ofstream{active_path} << "comp.lang.apl 0000000042 0000000007 y\n"
                               << "comp.lang.c++ 0000000200 0000000100 y\n";
    std::ofstream{subscriptions_path} << "comp.lang.apl:\n" << unsubscribed_newsrc_line("comp.lang.c++") << '\n';

    m_data_source.m_news_id = active_path.generic_string();
    g_lib = m_output_dir.generic_string();

    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;

    ASSERT_TRUE(multirc.use_multirc());
    EXPECT_TRUE(read_lines(newsrc.name).empty());

    unuse_multirc(&multirc);
}

TEST_F(NewsrcRotationTest, getNewsgroupPromptsForMissingNewsrcGroup)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "comp.lang.apl 0000000003 0000000001 y\n";
    ASSERT_EQ(1, m_data_source.m_act_sf.open(active_path, "", ""));

    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    newsrc.flags = RF_ADD_GROUPS | RF_ACTIVE;
    multirc.m_first = &newsrc;
    g_multirc = &multirc;
    g_newsrc_hash = new HashTable(3001, nullptr);

    g_pushback.push('n');
    testing::internal::CaptureStdout();
    const bool        found = get_newsgroup("comp.lang.apl", GNG_NONE);
    const std::string output = testing::internal::GetCapturedStdout();
    g_multirc = nullptr;

    EXPECT_FALSE(found);
    EXPECT_EQ("\nNewsgroup comp.lang.apl not in .newsrc -- subscribe? [ynYN] \n", output);
}

TEST_F(NewsrcRotationTest, getNewsgroupAppendsUnsubscribedMissingGroup)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "comp.lang.apl 0000000003 0000000001 y\n";
    ASSERT_EQ(1, m_data_source.m_act_sf.open(active_path, "", ""));

    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    newsrc.flags = RF_ADD_GROUPS | RF_ACTIVE;
    multirc.m_first = &newsrc;
    g_multirc = &multirc;
    g_newsrc_hash = new HashTable(3001, nullptr);
    g_append_unsub = true;

    g_pushback.push('n');
    testing::internal::CaptureStdout();
    const bool found = get_newsgroup("comp.lang.apl", GNG_NONE);
    (void) testing::internal::GetCapturedStdout();
    g_multirc = nullptr;

    EXPECT_FALSE(found);
    ASSERT_EQ(1, g_ng_order.order.size());
    NewsgroupData *group = g_ng_order.order[0];
    EXPECT_EQ("comp.lang.apl", group->rc_name());
    EXPECT_EQ(UNSUBSCRIBED_CHAR, group->m_subscribe_char);
    EXPECT_EQ(static_cast<int>(std::string_view{"comp.lang.apl"}.size() + 1), group->m_num_offset);
    group->show_subscribe_char();
    EXPECT_EQ(unsubscribed_newsrc_line("comp.lang.apl", " "), group->m_rc_line);
    group->hide_subscribe_char();
}

TEST_F(NewsrcRotationTest, getNewsgroupPromptsForUnsubscribedGroup)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "comp.lang.apl 0000000003 0000000001 y\n";
    m_data_source.m_news_id = active_path.generic_string();

    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;
    newsrc.flags = RF_NONE;
    std::ofstream{newsrc.name} << unsubscribed_newsrc_line("comp.lang.apl", " 1") << '\n';
    ASSERT_TRUE(multirc.use_multirc());

    g_pushback.push('n');
    testing::internal::CaptureStdout();
    const bool        found = get_newsgroup("comp.lang.apl", GNG_NONE);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_FALSE(found);
    EXPECT_NE(std::string::npos, output.find("\nNewsgroup comp.lang.apl is unsubscribed -- resubscribe? [yn] \n"));
    unuse_multirc(&multirc);
}

TEST_F(NewsrcRotationTest, getNewsgroupResubscribeRestoresUnthreadedFlag)
{
    const fs::path active_path = m_output_dir / "active";
    std::ofstream{active_path} << "comp.lang.apl 0000000003 0000000001 y\n";
    m_data_source.m_news_id = active_path.generic_string();

    Newsrc  newsrc = make_newsrc();
    Multirc multirc{};
    multirc.m_first = &newsrc;
    newsrc.flags = RF_NONE;
    std::ofstream{newsrc.name} << unsubscribed_newsrc_line("comp.lang.apl", " 0-3") << '\n';
    ASSERT_TRUE(multirc.use_multirc());

    g_pushback.push('y');
    testing::internal::CaptureStdout();
    const bool found = get_newsgroup("comp.lang.apl", GNG_NONE);
    (void) testing::internal::GetCapturedStdout();

    ASSERT_TRUE(found);
    ASSERT_NE(nullptr, g_newsgroup_ptr);
    EXPECT_EQ(':', g_newsgroup_ptr->m_subscribe_char);
    EXPECT_EQ(NF_UNTHREADED, g_newsgroup_ptr->m_flags & NF_UNTHREADED);
    EXPECT_EQ(RF_RC_CHANGED, newsrc.flags & RF_RC_CHANGED);
    unuse_multirc(&multirc);
}

TEST_F(NewsrcRotationTest, listNewsgroupsPrintsStatusAndNames)
{
    Newsrc newsrc = make_newsrc();
    g_newsgroup_data.reserve(2);
    g_ng_order.order.reserve(2);
    add_newsgroup(newsrc, "comp.lang.apl: 1-3");
    add_newsgroup(newsrc, unsubscribed_newsrc_line("comp.lang.c++", " 1-2"));
    g_ng_order.order[0]->m_to_read = ArticleUnread{-1};
    g_ng_order.order[1]->m_to_read = ArticleUnread{-2};

    testing::internal::CaptureStdout();
    list_newsgroups();
    const std::string output = testing::internal::GetCapturedStdout();

    const std::string expected = "\n  #  Status  Newsgroup\n  0 (UNSUB)  comp.lang.apl: 1-3\n"
                                 "  1   (DUP)  " +
                                 unsubscribed_newsrc_line("comp.lang.c++", " 1-2") + "\n";
    EXPECT_EQ(expected, output);
}
