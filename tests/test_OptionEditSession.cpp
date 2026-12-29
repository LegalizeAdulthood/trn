// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/OptionEditSession.h>
//
#include <config/common.h>
#include <trn/charsubst.h>
#include <trn/OptionDraft.h>

#include <gtest/gtest.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

struct OptionGroupToggle
{
    OptionFlags initial;
    OptionFlags expected;
};

void PrintTo(const OptionGroupToggle &value, std::ostream *output)
{
    *output << (value.initial & OF_INCLUDED ? "Included" : "") << (value.initial & OF_SEL ? "Expanded" : "Collapsed");
}

class OptionGroupToggleTest : public testing::TestWithParam<OptionGroupToggle>
{
};

struct OptionEditCase
{
    const char                     *name;
    std::optional<std::string_view> initial;
    std::string_view                oldval;
    std::string_view                parsed;
    std::optional<std::string_view> expected;
    int                             delta;
};

void PrintTo(const OptionEditCase &value, std::ostream *output)
{
    *output << value.name;
}

class OptionRecordEditTest : public testing::TestWithParam<OptionEditCase>
{
protected:
    void SetUp() override;

    OptionDraft       m_draft{OI_SCORE_LAST + 1};
    OptionEditSession m_session{&m_draft, nullptr};
};

void OptionRecordEditTest::SetUp()
{
    m_draft.set(OI_SAVE_DIR, "unrelated");
    if (GetParam().initial.has_value())
    {
        m_draft.set(OI_TERSE_OUTPUT, *GetParam().initial);
    }
}

} // namespace

TEST_P(OptionGroupToggleTest, togglesOnlyTheRequestedGroupsSelectionBit)
{
    OptionFlags       flags[]{OF_INCLUDED, GetParam().initial, OF_SEL};
    OptionEditSession session{nullptr, flags};

    session.toggle_group(1);

    EXPECT_EQ(GetParam().expected, flags[1]);
    EXPECT_EQ(OF_INCLUDED, flags[0]);
    EXPECT_EQ(OF_SEL, flags[2]);
}

INSTANTIATE_TEST_SUITE_P(SelectionAndInclusion, OptionGroupToggleTest,
                         testing::Values(OptionGroupToggle{OF_NONE, OF_SEL}, OptionGroupToggle{OF_SEL, OF_NONE},
                                         OptionGroupToggle{OF_INCLUDED, OF_INCLUDED | OF_SEL},
                                         OptionGroupToggle{OF_INCLUDED | OF_SEL, OF_INCLUDED}));

TEST_P(OptionRecordEditTest, recordsThePendingEditAndReturnsItsCountAdjustment)
{
    const OptionEditCase &edit = GetParam();

    const int delta = m_session.record_edit(OI_TERSE_OUTPUT, edit.initial.has_value(), edit.oldval, edit.parsed);

    EXPECT_EQ(edit.delta, delta);
    EXPECT_EQ(edit.expected, m_draft.value(OI_TERSE_OUTPUT));
    EXPECT_EQ(std::optional<std::string_view>{"unrelated"}, m_draft.value(OI_SAVE_DIR));
}

INSTANTIATE_TEST_SUITE_P(
    PendingEdits, OptionRecordEditTest,
    testing::Values(OptionEditCase{"NewValue", std::nullopt, "current", "new", "new", 1},
                    OptionEditCase{"NewValueEqualToCurrent", std::nullopt, "current", "current", "current", 1},
                    OptionEditCase{"ReplaceValue", "pending", "current", "new", "new", 0},
                    OptionEditCase{"RestoreCurrent", "pending", "current", "current", std::nullopt, -1},
                    OptionEditCase{"NewEmpty", std::nullopt, "current", "", "", 1},
                    OptionEditCase{"ReplaceWithEmpty", "pending", "current", "", "", 0},
                    OptionEditCase{"RestoreEmpty", "pending", "", "", std::nullopt, -1},
                    OptionEditCase{"QuotedCurrent", "pending", "\"current value\"", "current value", "current value",
                                   0}));
