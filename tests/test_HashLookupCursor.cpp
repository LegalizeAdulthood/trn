// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/HashLookupCursor.h>
//
#include <support/HashTableOwner.h>

#include <trn/hash.h>

#include <gtest/gtest.h>

#include <string>

using test_support::HashTableOwner;
using test_support::make_datum;

namespace
{

int add_extra_to_datum(int, HashDatum *data, int extra)
{
    data->dat_len += static_cast<unsigned>(extra);
    return 0;
}

int remove_matching_datum(int, HashDatum *data, int extra)
{
    return data->dat_len == static_cast<unsigned>(extra) ? -1 : 0;
}

class StoreLastHashTest : public testing::Test
{
protected:
    std::string    m_alpha{"alpha"};
    HashTableOwner m_table{};
};

class HashWalkTest : public testing::Test
{
protected:
    void store_values(unsigned alpha_length, unsigned beta_length, unsigned gamma_length);

    std::string    m_alpha{"alpha"};
    std::string    m_beta{"beta"};
    std::string    m_gamma{"gamma"};
    HashTableOwner m_table{1};
};

void HashWalkTest::store_values(unsigned alpha_length, unsigned beta_length, unsigned gamma_length)
{
    m_table.get()->store(m_alpha, make_datum(m_alpha, alpha_length));
    m_table.get()->store(m_beta, make_datum(m_beta, beta_length));
    m_table.get()->store(m_gamma, make_datum(m_gamma, gamma_length));
}

} // namespace

TEST(HashTest, fetchMissingReturnsEmptyDatum)
{
    HashTableOwner table{};

    const HashDatum data = g_hash_cursor.fetch(table.get(), "missing");

    EXPECT_EQ(nullptr, data.dat_ptr);
    EXPECT_EQ(0U, data.dat_len);
}

TEST_F(StoreLastHashTest, insertsTheLastMissingFetch)
{
    const HashDatum missing = g_hash_cursor.fetch(m_table.get(), m_alpha);
    ASSERT_EQ(nullptr, missing.dat_ptr);

    g_hash_cursor.store_last(make_datum(m_alpha, 3));

    EXPECT_EQ(3U, g_hash_cursor.fetch(m_table.get(), m_alpha).dat_len);
}

TEST_F(StoreLastHashTest, replacesTheLastExistingFetch)
{
    m_table.get()->store(m_alpha, make_datum(m_alpha, 3));
    const HashDatum existing = g_hash_cursor.fetch(m_table.get(), m_alpha);
    ASSERT_EQ(3U, existing.dat_len);

    g_hash_cursor.store_last(make_datum(m_alpha, 4));

    EXPECT_EQ(4U, g_hash_cursor.fetch(m_table.get(), m_alpha).dat_len);
}

TEST_F(HashWalkTest, updatesEveryWalkedEntry)
{
    store_values(1, 2, 3);

    g_hash_cursor.walk(m_table.get(), &add_extra_to_datum, 10);

    EXPECT_EQ(11U, g_hash_cursor.fetch(m_table.get(), m_alpha).dat_len);
    EXPECT_EQ(12U, g_hash_cursor.fetch(m_table.get(), m_beta).dat_len);
    EXPECT_EQ(13U, g_hash_cursor.fetch(m_table.get(), m_gamma).dat_len);
}

TEST_F(HashWalkTest, removesOnlyTheMatchingWalkedEntry)
{
    store_values(11, 12, 13);

    g_hash_cursor.walk(m_table.get(), &remove_matching_datum, 12);

    EXPECT_EQ(11U, g_hash_cursor.fetch(m_table.get(), m_alpha).dat_len);
    EXPECT_EQ(nullptr, g_hash_cursor.fetch(m_table.get(), m_beta).dat_ptr);
    EXPECT_EQ(13U, g_hash_cursor.fetch(m_table.get(), m_gamma).dat_len);
}
