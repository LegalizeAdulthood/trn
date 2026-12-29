// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <nntp/NntpCapabilities.h>
//
#include <gtest/gtest.h>

#include <initializer_list>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

using namespace testing;

class AdvertisedCapabilitySetTest : public Test
{
protected:
    void SetUp() override;

    NntpCapabilities m_capabilities;
};

void AdvertisedCapabilitySetTest::SetUp()
{
    for (const std::string_view line :
         {"VERSION 2 3", "READER", "POST", "IHAVE", "NEWNEWS", "LIST ACTIVE NEWSGROUPS OVERVIEW.FMT HEADERS",
          "OVER MSGID", "HDR", "MODE-READER", "STARTTLS", "AUTHINFO USER SASL", "SASL PLAIN SCRAM-SHA-256"})
    {
        m_capabilities.add(line);
    }
}

using CapabilityNameCase = std::pair<std::string_view, bool>;
using CapabilityArgumentCase = std::tuple<std::string_view, std::string_view, bool>;

class AdvertisedCapabilityNameTest : public AdvertisedCapabilitySetTest, public WithParamInterface<CapabilityNameCase>
{
};

class AdvertisedCapabilityArgumentTest : public AdvertisedCapabilitySetTest,
                                         public WithParamInterface<CapabilityArgumentCase>
{
};

TEST_P(AdvertisedCapabilityNameTest, findsOnlyAdvertisedNames)
{
    const CapabilityNameCase &input = GetParam();

    const bool present = m_capabilities.has(input.first);

    EXPECT_EQ(input.second, present);
}

INSTANTIATE_TEST_SUITE_P(AdvertisedAndMissing, AdvertisedCapabilityNameTest,
                         Values(CapabilityNameCase{"VERSION", true}, CapabilityNameCase{"READER", true},
                                CapabilityNameCase{"POST", true}, CapabilityNameCase{"IHAVE", true},
                                CapabilityNameCase{"NEWNEWS", true}, CapabilityNameCase{"LIST", true},
                                CapabilityNameCase{"OVER", true}, CapabilityNameCase{"HDR", true},
                                CapabilityNameCase{"MODE-READER", true}, CapabilityNameCase{"STARTTLS", true},
                                CapabilityNameCase{"AUTHINFO", true}, CapabilityNameCase{"SASL", true},
                                CapabilityNameCase{"XGTITLE", false}));

TEST_P(AdvertisedCapabilityArgumentTest, findsOnlyAdvertisedArguments)
{
    const auto &[name, argument, expected] = GetParam();

    const bool present = m_capabilities.has(name, argument);

    EXPECT_EQ(expected, present);
}

INSTANTIATE_TEST_SUITE_P(
    AdvertisedAndMissing, AdvertisedCapabilityArgumentTest,
    Values(CapabilityArgumentCase{"VERSION", "2", true}, CapabilityArgumentCase{"VERSION", "3", true},
           CapabilityArgumentCase{"LIST", "ACTIVE", true}, CapabilityArgumentCase{"LIST", "NEWSGROUPS", true},
           CapabilityArgumentCase{"LIST", "OVERVIEW.FMT", true}, CapabilityArgumentCase{"LIST", "HEADERS", true},
           CapabilityArgumentCase{"OVER", "MSGID", true}, CapabilityArgumentCase{"AUTHINFO", "USER", true},
           CapabilityArgumentCase{"AUTHINFO", "SASL", true}, CapabilityArgumentCase{"SASL", "SCRAM-SHA-256", true},
           CapabilityArgumentCase{"LIST", "SUBSCRIPTIONS", false}, CapabilityArgumentCase{"VERSION", "4", false},
           CapabilityArgumentCase{"XGTITLE", "comp.lang.apl", false}));

TEST_F(AdvertisedCapabilitySetTest, addingLinesDoesNotMarkTheSetAvailable)
{
    EXPECT_FALSE(m_capabilities.available);
}

class CapabilityLineTest : public Test
{
protected:
    void add_line(std::string_view line);

    std::string      m_line;
    NntpCapabilities m_capabilities;
};

void CapabilityLineTest::add_line(std::string_view line)
{
    m_line = line;
    m_capabilities.add(m_line);
}

using CapabilityLineNameCase = std::tuple<std::string_view, std::string_view, bool>;
using CapabilityLineArgumentCase = std::tuple<std::string_view, std::string_view, std::string_view, bool>;

class CapabilityLineNameTest : public CapabilityLineTest, public WithParamInterface<CapabilityLineNameCase>
{
protected:
    void SetUp() override
    {
        add_line(std::get<0>(GetParam()));
    }
};

class CapabilityLineArgumentTest : public CapabilityLineTest, public WithParamInterface<CapabilityLineArgumentCase>
{
protected:
    void SetUp() override
    {
        add_line(std::get<0>(GetParam()));
    }
};

constexpr const char *VARIANT_LIST_LINE = "lIsT\tactive  Newsgroups\tOVERVIEW.FMT\r\n";

TEST_P(CapabilityLineNameTest, recognizesOnlyAcceptedCapabilityNames)
{
    const auto &[line, name, expected] = GetParam();

    const bool present = m_capabilities.has(name);

    EXPECT_EQ(expected, present);
}

INSTANTIATE_TEST_SUITE_P(CaseVariants, CapabilityLineNameTest,
                         Values(CapabilityLineNameCase{VARIANT_LIST_LINE, "list", true}));

INSTANTIATE_TEST_SUITE_P(IgnoredLines, CapabilityLineNameTest,
                         Combine(Values("", "\r\n", ".", "#READER", "1READER", " READER", "\tREADER"),
                                 Values("READER", ""), Values(false)));

TEST_P(CapabilityLineArgumentTest, recognizesOnlyAcceptedCapabilityArguments)
{
    const auto &[line, name, argument, expected] = GetParam();

    const bool present = m_capabilities.has(name, argument);

    EXPECT_EQ(expected, present);
}

INSTANTIATE_TEST_SUITE_P(CaseAndWhitespaceVariants, CapabilityLineArgumentTest,
                         Values(CapabilityLineArgumentCase{VARIANT_LIST_LINE, "LIST", "ACTIVE", true},
                                CapabilityLineArgumentCase{VARIANT_LIST_LINE, "list", "newsgroups", true},
                                CapabilityLineArgumentCase{VARIANT_LIST_LINE, "LIST", "overview.fmt", true},
                                CapabilityLineArgumentCase{"oVeR\tmsgid\r\n", "over", "MSGID", true},
                                CapabilityLineArgumentCase{VARIANT_LIST_LINE, "LIST", "NEWS", false}));

INSTANTIATE_TEST_SUITE_P(PrivateExtensions, CapabilityLineArgumentTest,
                         Values(CapabilityLineArgumentCase{"XPRIVATE extension", "XPRIVATE", "extension", true}));
