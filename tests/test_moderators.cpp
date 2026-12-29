// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/moderators.h>
//
#include <support/MockNNTPConnection.h>

#include <trn/datasrc.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <tuple>

namespace
{

using ModeratorPatternCase = std::tuple<std::string_view, std::string_view, std::string_view>;

class ModeratorPatternTest : public testing::TestWithParam<ModeratorPatternCase>
{
protected:
    void SetUp() override;

    std::string m_rules;
    std::string m_group;
    std::string m_expected;
};

void ModeratorPatternTest::SetUp()
{
    m_rules = std::get<0>(GetParam());
    m_group = std::get<1>(GetParam());
    m_expected = std::get<2>(GetParam());
}

class MalformedModeratorRuleTest : public testing::TestWithParam<std::string_view>
{
protected:
    void SetUp() override;

    std::string m_rules;
};

void MalformedModeratorRuleTest::SetUp()
{
    m_rules = GetParam();
    m_rules += " comp.* : good+tag@example.test \r\n";
}

constexpr const char *FIRST_MATCH_RULES = "# comment\n\ncomp.lang.[ac]*:specific@example.test\n"
                                          "comp.*:general@example.test\n*:fallback@example.test\n";
constexpr const char *PATTERN_LIST_RULES = "comp.*,!comp.test,news.announce:shared@example.test\n"
                                           "*:other@example.test\n";

} // namespace

TEST_P(ModeratorPatternTest, choosesTheExpectedRecipient)
{
    const std::string recipient = moderator_address(m_group, m_rules);

    EXPECT_EQ(m_expected, recipient);
}

INSTANTIATE_TEST_SUITE_P(
    FirstMatchingRule, ModeratorPatternTest,
    testing::Values(ModeratorPatternCase{FIRST_MATCH_RULES, "comp.lang.c++", "specific@example.test"},
                    ModeratorPatternCase{FIRST_MATCH_RULES, "comp.test", "general@example.test"},
                    ModeratorPatternCase{FIRST_MATCH_RULES, "news.announce", "fallback@example.test"},
                    ModeratorPatternCase{"comp.*:only@example.test\n", "misc.test", ""}));

INSTANTIATE_TEST_SUITE_P(
    PercentExpansion, ModeratorPatternTest,
    testing::Values(ModeratorPatternCase{"*:%s@example.test\n", "comp.lang.c++", "comp-lang-c++@example.test"},
                    ModeratorPatternCase{"*:tag%%%s@example.test\n", "comp.test", "tag%comp-test@example.test"}));

INSTANTIATE_TEST_SUITE_P(
    PatternListsAndExclusions, ModeratorPatternTest,
    testing::Values(ModeratorPatternCase{PATTERN_LIST_RULES, "comp.lang.apl", "shared@example.test"},
                    ModeratorPatternCase{PATTERN_LIST_RULES, "news.announce", "shared@example.test"},
                    ModeratorPatternCase{PATTERN_LIST_RULES, "comp.test", "other@example.test"}));

TEST_P(MalformedModeratorRuleTest, ignoresTheRuleAndUsesTheValidFallback)
{
    const std::string recipient = moderator_address("comp.test", m_rules);

    EXPECT_EQ("good+tag@example.test", recipient);
}

INSTANTIATE_TEST_SUITE_P(IgnoredAndUnsafeRules, MalformedModeratorRuleTest,
                         testing::Values(" \t# comment\r\n", "missing colon\n", ":empty@example.test\n", "comp.*:\n",
                                         "comp.*:bad%q@example.test\n", "comp.*:%s%s@example.test\n",
                                         "comp.*:two addresses@example.test\n", "comp.*:bad<addr>@example.test\n"));

INSTANTIATE_TEST_SUITE_P(InvalidGroups, ModeratorPatternTest,
                         testing::Values(ModeratorPatternCase{"*:all@example.test", "", ""},
                                         ModeratorPatternCase{"*:all@example.test", "comp.test\nBcc: injected", ""}));
