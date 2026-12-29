/* test_CharSubstitution.cpp - unit tests for CharSubstitution
 * vi: set sw=4 ts=8 ai sm noet :
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/CharSubstitution.h>
//
#include <trn/IniSection.h>
#include <trn/UnicodeSubstitutionProfile.h>

#include <gtest/gtest.h>

#include <string_view>

TEST(UnicodeSubstitutionTest, instancesOwnTheirMappingSnapshot)
{
    UnicodeSubstitutionProfile profile;
    ASSERT_TRUE(profile.configure(IniSection{"unicode substitutions", {}, "U+2019 = old\n"}));
    CharSubstitution previous{'u', profile};
    ASSERT_TRUE(profile.configure(IniSection{"unicode substitutions", {}, "U+2019 = new\n"}));
    EXPECT_EQ("old", previous.substitute("\xE2\x80\x99"));
    EXPECT_EQ("new", CharSubstitution('u', profile).substitute("\xE2\x80\x99"));
}

TEST(UnicodeSubstitutionTest, preservesUnmappedScalarsAndEmbeddedNul)
{
    const std::string_view input{"\0\xC4\x80\xE4\xB8\xAD\xCC\x81\xF0\x9F\x98\x9A", 12};
    EXPECT_EQ(input, CharSubstitution('u', {}).substitute(input));
}

TEST(UnicodeSubstitutionTest, replacementTextIsNotRecursivelySubstituted)
{
    UnicodeSubstitutionProfile profile;
    ASSERT_TRUE(profile.configure(IniSection{"unicode substitutions", {}, "U+2019 = \xE2\x80\x94\nU+2014 = nested\n"}));
    EXPECT_EQ("\xE2\x80\x94", CharSubstitution('u', profile).substitute("\xE2\x80\x99"));
}
