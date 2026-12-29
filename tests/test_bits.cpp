// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/bits.h>
//
#include <support/MockNNTPConnection.h>
#include <tests/test_config.h>

#include <config/common.h>
#include <nntp/nntpclient.h>
#include <trn/Article.h>
#include <trn/cache.h>
#include <trn/datasrc.h>
#include <trn/ng.h>
#include <trn/ngdata.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace
{

namespace fs = std::filesystem;

using MockConnection = testing::StrictMock<MockNNTPConnection>;
using MockConnectionPtr = std::shared_ptr<MockConnection>;

class FindExistingArticlesTest : public testing::Test
{
protected:
    void SetUp() override
    {
        const testing::TestInfo *test_info = testing::UnitTest::GetInstance()->current_test_info();

        m_old_current_path = fs::current_path();
        m_old_article_list = std::move(g_cache.article_list);
        m_old_newsgroup_ptr = g_newsgroup_ptr;
        m_old_data_source = g_data_source;
        m_old_abs_first = g_abs_first;
        m_old_first_art = g_first_art;
        m_old_last_art = g_last_art;
        m_old_first_cached = g_cache.first_cached;
        m_old_last_cached = g_cache.last_cached;
        m_old_first_subject = g_subj.first;
        m_old_cached_all_in_range = g_cache.cached_all_in_range;
        m_old_nntp_link = g_nntp.link;
        m_old_last_command = g_nntp.last_command;
        g_nntp.gets_clear_buffer();

        m_output_dir = fs::path{TRN_TEST_TMP_DIR} / test_info->test_suite_name() / test_info->name();
        std::error_code error;
        fs::remove_all(m_output_dir, error);
        ASSERT_FALSE(error);
        fs::create_directories(m_output_dir, error);
        ASSERT_FALSE(error);
        fs::current_path(m_output_dir, error);
        ASSERT_FALSE(error);

        g_cache.article_list.clear();
        g_newsgroup_ptr = &m_group;
        g_data_source = &m_data_source;
        g_abs_first = ArticleNum{1};
        g_first_art = ArticleNum{1};
        g_last_art = ArticleNum{5};
        g_cache.first_cached = ArticleNum{1};
        g_cache.last_cached = ArticleNum{};
        g_subj.first = nullptr;
        g_cache.cached_all_in_range = false;
        g_nntp.link.connection.reset();
        g_nntp.link.flags = NNTP_NEW_CMD_OK;
        g_nntp.last_command.clear();

        m_data_source.m_flags = DF_NONE;
        m_group.m_abs_first = ArticleNum{1};
        m_group.m_ng_max = ArticleNum{5};

        for (long num = 1; num <= 5; ++num)
        {
            g_cache.ptr(ArticleNum{num})->m_flags = AF_EXISTS;
        }
    }

    void TearDown() override
    {
        std::error_code error;
        fs::current_path(m_old_current_path, error);
        fs::remove_all(m_output_dir, error);

        g_cache.article_list = std::move(m_old_article_list);
        g_newsgroup_ptr = m_old_newsgroup_ptr;
        g_data_source = m_old_data_source;
        g_abs_first = m_old_abs_first;
        g_first_art = m_old_first_art;
        g_last_art = m_old_last_art;
        g_cache.first_cached = m_old_first_cached;
        g_cache.last_cached = m_old_last_cached;
        g_subj.first = m_old_first_subject;
        g_cache.cached_all_in_range = m_old_cached_all_in_range;
        g_nntp.gets_clear_buffer();
        g_nntp.link = m_old_nntp_link;
        g_nntp.last_command = m_old_last_command;
    }

    void write_file(std::string_view name)
    {
        std::ofstream{m_output_dir / name} << "article\n";
    }

    bool article_exists(long num) const
    {
        return g_cache.article_list.at(ArticleNum{num}).m_flags & AF_EXISTS;
    }

    void use_remote_connection()
    {
        m_data_source.m_flags = DF_REMOTE;
        m_connection = std::make_shared<MockConnection>();
        g_nntp.link.connection = m_connection;
        g_nntp.link.flags = NNTP_NEW_CMD_OK;
    }

    fs::path                      m_old_current_path;
    fs::path                      m_output_dir;
    std::map<ArticleNum, Article> m_old_article_list;
    NewsgroupData                *m_old_newsgroup_ptr{};
    DataSource                   *m_old_data_source{};
    ArticleNum                    m_old_abs_first{};
    ArticleNum                    m_old_first_art{};
    ArticleNum                    m_old_last_art{};
    ArticleNum                    m_old_first_cached{};
    ArticleNum                    m_old_last_cached{};
    Subject                      *m_old_first_subject{};
    bool                          m_old_cached_all_in_range{};
    NNTPLink                      m_old_nntp_link{};
    std::string                   m_old_last_command;
    DataSource                    m_data_source{};
    NewsgroupData                 m_group{};
    MockConnectionPtr             m_connection;
};

} // namespace

TEST_F(FindExistingArticlesTest, scansOnlyPlainNumericArticleFilenames)
{
    write_file("1");
    write_file("3");
    write_file("4.txt");
    write_file("5x");

    find_existing_articles();

    EXPECT_TRUE(article_exists(1));
    EXPECT_FALSE(article_exists(2));
    EXPECT_TRUE(article_exists(3));
    EXPECT_FALSE(article_exists(4));
    EXPECT_FALSE(article_exists(5));
    EXPECT_EQ(ArticleNum{1}, g_abs_first);
    EXPECT_EQ(ArticleNum{3}, g_last_art);
    EXPECT_EQ(ArticleNum{1}, m_group.m_abs_first);
    EXPECT_EQ(ArticleNum{3}, m_group.m_ng_max);
}

TEST_F(FindExistingArticlesTest, remoteListgroupMarksReturnedArticleNumbers)
{
    use_remote_connection();
    EXPECT_CALL(*m_connection, write_line(testing::StrEq("LISTGROUP"), testing::_));
    EXPECT_CALL(*m_connection, read_line(testing::_))
        .WillOnce(testing::Return("211 list of article numbers follows"))
        .WillOnce(testing::Return("0"))
        .WillOnce(testing::Return("2"))
        .WillOnce(testing::Return("4"))
        .WillOnce(testing::Return("."));

    find_existing_articles();

    EXPECT_FALSE(article_exists(1));
    EXPECT_TRUE(article_exists(2));
    EXPECT_FALSE(article_exists(3));
    EXPECT_TRUE(article_exists(4));
    EXPECT_FALSE(article_exists(5));
}
