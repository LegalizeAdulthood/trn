// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/string-algos.h>
//
#include <config/common.h>

#include <gtest/gtest.h>

#include <ostream>
#include <string>
#include <string_view>

using namespace testing;

namespace
{

struct StringAlgosTest : Test
{
protected:
    void configure_before_after(std::string_view before, std::string_view after)
    {
        m_buffer = before;
        m_after = after;
    }

    std::string m_buffer;
    std::string m_after;
};

} // namespace

TEST_F(StringAlgosTest, skipEqNullPtr)
{
    const char *buffer{};

    const char *pos = skip_eq(buffer, ' ');

    ASSERT_EQ(nullptr, pos);
}

TEST_F(StringAlgosTest, skipEqNoChange)
{
    configure_before_after("No change.", "No change.");

    const char *pos = skip_eq(m_buffer.data(), ' ');

    ASSERT_EQ(m_after, std::string_view{pos});
}

TEST_F(StringAlgosTest, skipEqMiddle)
{
    configure_before_after("   This is a test.", "This is a test.");

    const char *pos = skip_eq(m_buffer.data(), ' ');

    ASSERT_EQ(m_after, std::string_view{pos});
}

TEST_F(StringAlgosTest, skipEqEnd)
{
    configure_before_after("       ", "");

    const char *pos = skip_eq(m_buffer.data(), ' ');

    ASSERT_EQ(m_after, std::string_view{pos});
}

TEST_F(StringAlgosTest, skipEqStringView)
{
    std::string_view text{"   This is a test."};

    ASSERT_EQ(std::string_view{"This is a test."}, skip_eq(text, ' '));
}

TEST_F(StringAlgosTest, skipNeStringView)
{
    std::string_view text{"This is a test."};

    ASSERT_EQ(std::string_view{" is a test."}, skip_ne(text, ' '));
}

TEST_F(StringAlgosTest, skipDigitsStringView)
{
    std::string_view text{"1965 was a good year for television."};

    ASSERT_EQ(std::string_view{" was a good year for television."}, skip_digits(text));
}

TEST_F(StringAlgosTest, skipSpaceStringView)
{
    std::string_view text{" \t\f\v\r\nThere's plenty of space in here."};

    ASSERT_EQ(std::string_view{"There's plenty of space in here."}, skip_space(text));
}

TEST_F(StringAlgosTest, skipNonSpaceStringView)
{
    std::string_view text{"Hello, world!"};

    ASSERT_EQ(std::string_view{" world!"}, skip_non_space(text));
}

TEST_F(StringAlgosTest, skipAlphaStringView)
{
    std::string_view text{"Hello, world!"};

    ASSERT_EQ(std::string_view{", world!"}, skip_alpha(text));
}

TEST_F(StringAlgosTest, skipNonAlphaStringView)
{
    std::string_view text{"123 Hello, world!"};

    ASSERT_EQ(std::string_view{"Hello, world!"}, skip_non_alpha(text));
}

TEST_F(StringAlgosTest, skipHorSpaceNullPtr)
{
    const char *buffer{};

    ASSERT_EQ(nullptr, skip_hor_space(buffer));
}

TEST_F(StringAlgosTest, skipHorSpaceNoChange)
{
    configure_before_after("No change.", "No change.");

    const char *pos = skip_hor_space(m_buffer.data());

    ASSERT_EQ(m_after, std::string_view{pos});
}

TEST_F(StringAlgosTest, skipHorSpaceMiddleTab)
{
    configure_before_after("\t\t\tHello, world!", "Hello, world!");

    const char *pos = skip_hor_space(m_buffer.data());

    ASSERT_EQ(m_after, std::string_view{pos});
}

TEST_F(StringAlgosTest, skipHorSpaceMiddleSpace)
{
    configure_before_after("   Hello, world!", "Hello, world!");

    const char *pos = skip_hor_space(m_buffer.data());

    ASSERT_EQ(m_after, std::string_view{pos});
}

TEST_F(StringAlgosTest, skipHorSpaceStringView)
{
    std::string_view text{" \t\tHello, world!"};

    ASSERT_EQ(std::string_view{"Hello, world!"}, skip_hor_space(text));
}

TEST_F(StringAlgosTest, isHorSpaceNul)
{
    ASSERT_FALSE(is_hor_space('\0'));
}

namespace
{

struct HorizontalSpaceCase
{
    const char *name;
    char        input;
    bool        expected;
};

void PrintTo(const HorizontalSpaceCase &value, std::ostream *out)
{
    *out << value.name;
}

class HorizontalSpaceInputTest : public TestWithParam<HorizontalSpaceCase>
{
};

} // namespace

TEST_P(HorizontalSpaceInputTest, classifiesOneCharacter)
{
    const bool horizontal = is_hor_space(GetParam().input);

    EXPECT_EQ(GetParam().expected, horizontal);
}

INSTANTIATE_TEST_SUITE_P(
    WhitespaceAndPrintableCharacters, HorizontalSpaceInputTest,
    Values(HorizontalSpaceCase{"Space", ' ', true}, HorizontalSpaceCase{"Tab", '\t', true},
           HorizontalSpaceCase{"CarriageReturn", '\r', false}, HorizontalSpaceCase{"LineFeed", '\n', false},
           HorizontalSpaceCase{"VerticalTab", '\v', false}, HorizontalSpaceCase{"LowercaseA", 'a', false},
           HorizontalSpaceCase{"Exclamation", '!', false}, HorizontalSpaceCase{"UppercaseB", 'B', false}));
