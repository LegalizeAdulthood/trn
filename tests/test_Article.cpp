// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/Article.h>
//
#include <support/mock_env.h>
#include <tests/test_config.h>

#include <config/common.h>
#include <nntp/nntpclient.h>
#include <trn/bits.h>
#include <trn/cache.h>
#include <trn/datasrc.h>
#include <trn/final.h>
#include <trn/hash.h>
#include <trn/head.h>
#include <trn/kfile.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rcstuff.h>
#include <trn/rthread.h>
#include <trn/Subject.h>
#include <trn/terminal.h>
#include <trn/trn.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace
{

int compare_newsgroup_name(std::string_view key, HashDatum data)
{
    const NewsgroupData *group = reinterpret_cast<NewsgroupData *>(data.dat_ptr);

    return key.compare(group->rc_name());
}

class XrefChaseTest : public testing::Test
{
protected:
    void SetUp() override
    {
        m_old_article_list = std::move(g_cache.article_list);
        m_old_newsgroup_ptr = g_newsgroup_ptr;
        m_old_data_source = g_data_source;
        m_old_newsrc_hash = g_newsrc_hash;
        m_old_newsgroup_name = g_newsgroup_name;
        m_old_abs_first = g_abs_first;
        m_old_first_art = g_first_art;
        m_old_last_art = g_last_art;
        m_old_check_count = g_check_count;
        m_old_output_chase_phrase = g_output_chase_phrase;

        g_cache.article_list.clear();
        g_newsrc_hash = new HashTable(17, compare_newsgroup_name);
        g_data_source = &m_data_source;
        g_newsgroup_name = "comp.lang.apl";
        g_newsgroup_ptr = &m_current_group;
        g_abs_first = ArticleNum{1};
        g_first_art = ArticleNum{1};
        g_last_art = ArticleNum{10};
        g_check_count = 0;
        g_output_chase_phrase = false;

        m_newsrc.flags = RF_NONE;
        m_newsrc.data_source = &m_data_source;
        configure_group(m_current_group, "comp.lang.apl", "", ArticleUnread{1});
        configure_group(m_target_group, "comp.lang.cpp", "1-4", ArticleUnread{6});
        store_group(m_current_group);
        store_group(m_target_group);
    }

    void TearDown() override
    {
        chase_xrefs(false);
        delete g_newsrc_hash;
        g_cache.article_list = std::move(m_old_article_list);
        g_newsgroup_ptr = m_old_newsgroup_ptr;
        g_data_source = m_old_data_source;
        g_newsrc_hash = m_old_newsrc_hash;
        g_newsgroup_name = m_old_newsgroup_name;
        g_abs_first = m_old_abs_first;
        g_first_art = m_old_first_art;
        g_last_art = m_old_last_art;
        g_check_count = m_old_check_count;
        g_output_chase_phrase = m_old_output_chase_phrase;
    }

    void configure_group(NewsgroupData &group, std::string_view name, std::string_view numbers, ArticleUnread unread)
    {
        group = {};
        group.m_rc = &m_newsrc;
        group.m_rc_line.assign(name);
        group.m_rc_line += ": ";
        group.m_rc_line += numbers;
        group.m_num_offset = static_cast<int>(name.size()) + 1;
        group.m_subscribe_char = ':';
        group.m_abs_first = ArticleNum{1};
        group.m_ng_max = ArticleNum{10};
        group.m_to_read = unread;
        group.hide_subscribe_char();
    }

    void store_group(NewsgroupData &group)
    {
        HashDatum data{};
        data.dat_ptr = reinterpret_cast<char *>(&group);
        data.dat_len = static_cast<unsigned>(group.rc_name().size());
        g_newsrc_hash->store(group.rc_name(), data);
    }

    Article *add_xref_article()
    {
        Article *article = g_cache.ptr(ArticleNum{1});
        article->m_flags = AF_EXISTS | AF_UNREAD;
        article->set_cached_line(XREF_LINE, "news.example comp.lang.apl:1 comp.lang.cpp:5");
        return article;
    }

    std::string visible_rc_line(const NewsgroupData &group) const
    {
        std::string line = group.m_rc_line;
        line[static_cast<std::size_t>(group.m_num_offset - 1)] = group.m_subscribe_char;
        return line;
    }

    std::map<ArticleNum, Article> m_old_article_list;
    NewsgroupData                *m_old_newsgroup_ptr{};
    DataSource                   *m_old_data_source{};
    HashTable                    *m_old_newsrc_hash{};
    std::string                   m_old_newsgroup_name;
    ArticleNum                    m_old_abs_first{};
    ArticleNum                    m_old_first_art{};
    ArticleNum                    m_old_last_art{};
    int                           m_old_check_count{};
    bool                          m_old_output_chase_phrase{};
    DataSource                    m_data_source{};
    Newsrc                        m_newsrc{};
    NewsgroupData                 m_current_group{};
    NewsgroupData                 m_target_group{};
};

} // namespace

TEST_F(XrefChaseTest, markAsReadChasesXrefToOtherGroup)
{
    Article *article = add_xref_article();

    article->mark_as_read();
    EXPECT_TRUE(chase_xrefs(false));

    EXPECT_EQ("comp.lang.cpp: 1-5", visible_rc_line(m_target_group));
    EXPECT_EQ(ArticleUnread{5}, m_target_group.m_to_read);
}

#ifdef MARK_XREFS_UNREAD
TEST_F(XrefChaseTest, unmarkAsReadChasesXrefToOtherGroup)
{
    configure_group(m_target_group, "comp.lang.cpp", "1-5", ArticleUnread{5});
    store_group(m_target_group);
    Article *article = add_xref_article();
    article->m_flags &= ~AF_UNREAD;

    article->unmark_as_read();
    EXPECT_TRUE(chase_xrefs(false));

    EXPECT_EQ("comp.lang.cpp: 1-4", visible_rc_line(m_target_group));
    EXPECT_EQ(ArticleUnread{6}, m_target_group.m_to_read);
}
#endif

using namespace testing;

TEST(ArticleCacheTest, setCachedLineParsesLineCount)
{
    Article article{};

    article.set_cached_line(LINES_LINE, "42junk");

    EXPECT_EQ(42, article.m_lines);
}

TEST(ArticleCacheTest, setCachedLineParsesByteCount)
{
    Article article{};

    article.set_cached_line(BYTES_LINE, "1234junk");

    EXPECT_EQ(1234, article.m_bytes);
}

namespace
{

namespace fs = std::filesystem;

class SubjectStorageTest : public testing::Test
{
protected:
    void SetUp() override
    {
        m_old_current_path = fs::current_path();
        m_old_article_list = std::move(g_cache.article_list);
        m_old_data_source = g_data_source;
        m_old_newsgroup_ptr = g_newsgroup_ptr;
        m_old_abs_first = g_abs_first;
        m_old_first_art = g_first_art;
        m_old_last_art = g_last_art;
        m_old_target = g_nav.target;
        m_old_curr_artp = g_nav.current.art;
        m_old_in_ng = g_in_ng;
        m_old_kf_state = g_kill_store.state;
        m_old_threaded_group = g_threaded_group;
        m_old_thread_always = g_thread_always;
        m_old_int_count = g_int_count;
        m_old_subj_line = g_subj_line;
        m_old_page_line = g_page_line;
        m_old_tc_lines = g_tc_LINES;
        m_old_tc_cols = g_tc_COLS;
        m_old_tc_am = g_tc_AM;
        m_old_term_line = g_term_line;
        m_old_term_col = g_term_col;

        const testing::TestInfo *test_info = testing::UnitTest::GetInstance()->current_test_info();
        m_output_dir = fs::path{TRN_TEST_TMP_DIR} / test_info->test_suite_name() / test_info->name();

        std::error_code error;
        fs::remove_all(m_output_dir, error);
        ASSERT_FALSE(error) << error.message();
        fs::create_directories(m_output_dir, error);
        ASSERT_FALSE(error) << error.message();
        std::ofstream{m_output_dir / "1"} << "article 1\n";
        std::ofstream{m_output_dir / "2"} << "article 2\n";
        fs::current_path(m_output_dir, error);
        ASSERT_FALSE(error) << error.message();

        g_cache.article_list.clear();
        g_data_source = &m_data_source;
        g_newsgroup_ptr = &m_group;
        g_abs_first = ArticleNum{1};
        g_first_art = ArticleNum{1};
        g_last_art = ArticleNum{2};
        g_nav.target.num = ArticleNum{};
        g_nav.current.art = nullptr;
        g_nav.target.art = nullptr;
        g_in_ng = false;
        g_kill_store.state = KFS_NONE;
        g_threaded_group = false;
        g_thread_always = false;
        g_int_count = 0;
        g_subj_line = std::string{};
        g_page_line = 1;
        g_tc_LINES = 200;
        g_tc_COLS = 200;
        g_tc_AM = false;

        m_data_source.m_flags = DF_NONE;
        m_group.m_rc_line = "comp.lang.apl: ";
        m_group.m_num_offset = static_cast<int>(std::string{"comp.lang.apl"}.size()) + 1;
        m_group.m_abs_first = g_abs_first;
        m_group.m_ng_max = g_last_art;
        m_group.m_to_read = ArticleUnread{2};

        build_cache();
    }

    void TearDown() override
    {
        close_cache();

        std::error_code error;
        fs::current_path(m_old_current_path, error);
        fs::remove_all(m_output_dir, error);

        g_cache.article_list = std::move(m_old_article_list);
        g_data_source = m_old_data_source;
        g_newsgroup_ptr = m_old_newsgroup_ptr;
        g_abs_first = m_old_abs_first;
        g_first_art = m_old_first_art;
        g_last_art = m_old_last_art;
        g_nav.target = m_old_target;
        g_nav.current.art = m_old_curr_artp;
        g_in_ng = m_old_in_ng;
        g_kill_store.state = m_old_kf_state;
        g_threaded_group = m_old_threaded_group;
        g_thread_always = m_old_thread_always;
        g_int_count = m_old_int_count;
        g_subj_line = m_old_subj_line;
        g_page_line = m_old_page_line;
        g_tc_LINES = m_old_tc_lines;
        g_tc_COLS = m_old_tc_cols;
        g_tc_AM = m_old_tc_am;
        g_term_line = m_old_term_line;
        g_term_col = m_old_term_col;
    }

    DataSource                    m_data_source{};
    NewsgroupData                 m_group{};
    fs::path                      m_old_current_path;
    fs::path                      m_output_dir;
    std::map<ArticleNum, Article> m_old_article_list;
    DataSource                   *m_old_data_source{};
    NewsgroupData                *m_old_newsgroup_ptr{};
    ArticleNum                    m_old_abs_first{};
    ArticleNum                    m_old_first_art{};
    ArticleNum                    m_old_last_art{};
    ArticleLocation               m_old_target{};
    Article                      *m_old_curr_artp{};
    bool                          m_old_in_ng{};
    KillFileStateFlags            m_old_kf_state{KFS_NONE};
    bool                          m_old_threaded_group{};
    bool                          m_old_thread_always{};
    int                           m_old_int_count{};
    std::optional<std::string>    m_old_subj_line;
    int                           m_old_page_line{};
    int                           m_old_tc_lines{};
    int                           m_old_tc_cols{};
    bool                          m_old_tc_am{};
    int                           m_old_term_line{};
    int                           m_old_term_col{};
};

} // namespace

TEST_F(SubjectStorageTest, setSubjectLineStripsReplyPrefixAndSharesSubject)
{
    Article *first = g_cache.ptr(ArticleNum{1});
    Article *second = g_cache.ptr(ArticleNum{2});

    first->set_subj_line("Re: Shared Topic");
    second->set_subj_line("Shared Topic");

    ASSERT_NE(nullptr, first->m_subj);
    ASSERT_NE(nullptr, second->m_subj);
    EXPECT_EQ(first->m_subj, second->m_subj);
    EXPECT_EQ("Re: Shared Topic", first->get_cached_line_text(SUBJ_LINE, false));
    EXPECT_EQ("Shared Topic", second->get_cached_line_text(SUBJ_LINE, false));
    EXPECT_EQ(1, g_subj.count);
}

TEST_F(SubjectStorageTest, setSubjectLineStoresPlainSubject)
{
    Article *article = g_cache.ptr(ArticleNum{1});

    article->set_subj_line("Plain Topic");

    ASSERT_NE(nullptr, article->m_subj);
    EXPECT_EQ("Plain Topic", article->get_cached_line_text(SUBJ_LINE, false));
    EXPECT_EQ("Plain Topic", article->m_subj->stripped_view());
    EXPECT_FALSE(article->m_flags & AF_HAS_RE);
}

TEST_F(SubjectStorageTest, setSubjectLineDecodesEncodedReplyPrefix)
{
    Article *article = g_cache.ptr(ArticleNum{1});

    article->set_subj_line("=?US-ASCII?B?UmU6IEVuY29kZWQgVG9waWM=?=");

    ASSERT_NE(nullptr, article->m_subj);
    EXPECT_EQ("Re: Encoded Topic", article->get_cached_line_text(SUBJ_LINE, false));
    EXPECT_EQ("Encoded Topic", article->m_subj->stripped_view());
    EXPECT_TRUE(article->m_flags & AF_HAS_RE);
}

TEST_F(SubjectStorageTest, replacingSubjectUpdatesHashKey)
{
    Article *first = g_cache.ptr(ArticleNum{1});
    Article *second = g_cache.ptr(ArticleNum{2});

    first->set_subj_line("Original Topic");
    Subject *original = first->m_subj;

    first->set_subj_line("Replacement Topic");
    second->set_subj_line("Original Topic");

    ASSERT_NE(nullptr, first->m_subj);
    ASSERT_NE(nullptr, second->m_subj);
    EXPECT_EQ(original, first->m_subj);
    EXPECT_NE(first->m_subj, second->m_subj);
    EXPECT_EQ("Replacement Topic", first->get_cached_line_text(SUBJ_LINE, false));
    EXPECT_EQ("Original Topic", second->get_cached_line_text(SUBJ_LINE, false));
    EXPECT_EQ(2, g_subj.count);
}

TEST_F(SubjectStorageTest, outputSubjectPrintsArticleNumberAndSubject)
{
    Article *article = g_cache.ptr(ArticleNum{1});
    article->set_subj_line("A Subject");

    testing::internal::CaptureStdout();
    const bool        stopped = output_subject(*article, 0);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_FALSE(stopped);
    EXPECT_EQ("1     A Subject\n", output);
}

TEST_F(SubjectStorageTest, outputSubjectPrintsCustomSubjectLine)
{
    Article *article = g_cache.ptr(ArticleNum{1});
    article->set_subj_line("A Subject");
    g_subj_line = std::string{"[%s]"};
    g_in_ng = true;
    g_nav.target.art = article;

    testing::internal::CaptureStdout();
    const bool        stopped = output_subject(*article, 0);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_FALSE(stopped);
    EXPECT_EQ("1     [A Subject]\n", output);
}

TEST_F(SubjectStorageTest, outputSubjectReadsCustomSubjectLineFromEnvironment)
{
    trn::testing::MockEnvironment env;
    env.expect_env("SUBJLINE", "[%s]");
    Article *article = g_cache.ptr(ArticleNum{1});
    article->set_subj_line("A Subject");
    g_subj_line = std::nullopt;
    g_in_ng = true;
    g_nav.target.art = article;

    testing::internal::CaptureStdout();
    const bool        stopped = output_subject(*article, 0);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_FALSE(stopped);
    EXPECT_EQ("1     [A Subject]\n", output);
}

TEST_F(SubjectStorageTest, threadArticleBuildsParentChainFromReferences)
{
    Article *article = g_cache.ptr(ArticleNum{1});
    article->m_date = 100;
    article->m_msg_id = "<child@example.com>";
    article->set_subj_line("A Subject");

    ASSERT_TRUE(article->valid_article());

    const std::string original_references{"<grand@example.com> <parent@example.com>"};
    std::string       references{original_references};

    article->thread_article(references);

    EXPECT_EQ(original_references, references);

    Article *parent = article->m_parent;
    ASSERT_NE(nullptr, parent);
    Article *grandparent = parent->m_parent;
    ASSERT_NE(nullptr, grandparent);

    EXPECT_EQ(parent, grandparent->m_child1);
    EXPECT_EQ(article, parent->m_child1);
    EXPECT_EQ(grandparent, article->m_subj->m_thread);
    ASSERT_TRUE(parent->m_msg_id);
    ASSERT_TRUE(grandparent->m_msg_id);
    EXPECT_EQ("<parent@example.com>", *parent->m_msg_id);
    EXPECT_EQ("<grand@example.com>", *grandparent->m_msg_id);
}
