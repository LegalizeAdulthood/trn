// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/HashTable.h>
//
#include <support/HashTableOwner.h>

#include <trn/hash.h>

#include <gtest/gtest.h>

#include <cctype>
#include <string>
#include <string_view>

using test_support::HashTableOwner;
using test_support::make_datum;

namespace
{

int case_insensitive_cmp(std::string_view key, HashDatum data)
{
    const std::string_view data_view{data.dat_ptr, key.size()};

    for (std::string_view::size_type idx = 0; idx < key.size(); ++idx)
    {
        const auto key_ch = static_cast<unsigned char>(key[idx]);
        const auto data_ch = static_cast<unsigned char>(data_view[idx]);
        const int  diff = std::tolower(key_ch) - std::tolower(data_ch);

        if (diff != 0)
        {
            return diff;
        }
    }
    return 0;
}

} // namespace

TEST(HashTest, storeAndFetchFindsCollidingEntries)
{
    HashTableOwner table{1};
    std::string    alpha{"alpha"};
    std::string    beta{"beta"};

    table.get()->store(alpha, make_datum(alpha, 11));
    table.get()->store(beta, make_datum(beta, 22));

    const HashDatum alpha_data = g_hash_cursor.fetch(table.get(), alpha);
    const HashDatum beta_data = g_hash_cursor.fetch(table.get(), beta);

    EXPECT_EQ(alpha.data(), alpha_data.dat_ptr);
    EXPECT_EQ(11U, alpha_data.dat_len);
    EXPECT_EQ(beta.data(), beta_data.dat_ptr);
    EXPECT_EQ(22U, beta_data.dat_len);
}

TEST(HashTest, storeAcceptsBoundedStringViewKeys)
{
    HashTableOwner         table{};
    const std::string      buffer{"prefix-key-suffix"};
    std::string            key{"key"};
    const std::size_t      key_pos = buffer.find(key);
    const std::string_view key_view{buffer.data() + key_pos, key.size()};

    table.get()->store(key_view, make_datum(key, 33));

    const HashDatum data = g_hash_cursor.fetch(table.get(), key);

    EXPECT_EQ(key.data(), data.dat_ptr);
    EXPECT_EQ(33U, data.dat_len);
}

TEST(HashTest, storeReplacesExistingDatum)
{
    HashTableOwner table{};
    std::string    alpha{"alpha"};

    table.get()->store(alpha, make_datum(alpha, 1));
    table.get()->store(alpha, make_datum(alpha, 2));

    const HashDatum data = g_hash_cursor.fetch(table.get(), alpha);

    EXPECT_EQ(alpha.data(), data.dat_ptr);
    EXPECT_EQ(2U, data.dat_len);
}

TEST(HashTest, deleteRemovesOnlyMatchingKey)
{
    HashTableOwner table{1};
    std::string    alpha{"alpha"};
    std::string    beta{"beta"};

    table.get()->store(alpha, make_datum(alpha, 10));
    table.get()->store(beta, make_datum(beta, 20));

    table.get()->erase(alpha);

    EXPECT_EQ(nullptr, g_hash_cursor.fetch(table.get(), alpha).dat_ptr);
    EXPECT_EQ(20U, g_hash_cursor.fetch(table.get(), beta).dat_len);
}

TEST(HashTest, customComparatorIsUsed)
{
    HashTableOwner table{1, case_insensitive_cmp};
    std::string    alpha{"Alpha"};

    table.get()->store(alpha, make_datum(alpha, 44));

    const HashDatum data = g_hash_cursor.fetch(table.get(), "alpha");

    EXPECT_EQ(alpha.data(), data.dat_ptr);
    EXPECT_EQ(44U, data.dat_len);
}
