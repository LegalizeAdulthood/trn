/* OptionEditSession.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/OptionEditSession.h>

#include <trn/OptionDraft.h>

#include <utility>

bool OptionEditSession::contains(OptionIndex num)
{
    return draft != nullptr && draft->contains(num);
}

std::optional<std::string_view> OptionEditSession::value(OptionIndex num)
{
    return draft != nullptr ? draft->value(num) : std::nullopt;
}

void OptionEditSession::toggle_group(int row)
{
    flags[row] ^= OF_SEL;
}

int OptionEditSession::record_edit(OptionIndex option, bool had_draft, std::string_view oldval,
                                   std::string_view parsed_value)
{
    int delta = 0;
    if (had_draft)
    {
        draft->erase(option);
        --delta;
    }
    if (!had_draft || oldval != parsed_value)
    {
        draft->set(option, parsed_value);
        ++delta;
    }
    return delta;
}

OptionDraft *OptionEditSession::attach(OptionDraft *new_draft)
{
    return std::exchange(draft, new_draft);
}
