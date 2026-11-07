/* UnicodeSubstitutionProfile.cpp
 * vi: set sw=4 ts=8 ai sm noet :
 */
// Copyright (c) 2026, Richard Thomson
/*
 * Permission is hereby granted to copy, reproduce, redistribute or otherwise
 * use this software as long as: there is no monetary profit gained
 * specifically from the use or reproduction of this software, it is not
 * sold, rented, traded or otherwise marketed, and this copyright notice is
 * included prominently in any copy made.
 *
 * The authors make no claims as to the fitness or correctness of this software
 * for any use whatsoever, and it is provided as is. Any use of this software
 * is at the user's own risk.
 */

#include <trn/UnicodeSubstitutionProfile.h>

#include <trn/IniSection.h>

#include <algorithm>
#include <charconv>
#include <system_error>
#include <utility>

namespace
{

bool valid_utf8(std::string_view text)
{
    while (!text.empty())
    {
        const Utf8Scalar scalar = decode_utf8_scalar(text);
        if (scalar.code_point == INVALID_CODE_POINT)
        {
            return false;
        }
        text.remove_prefix(scalar.byte_count);
    }
    return true;
}

} // namespace

bool UnicodeSubstitutionProfile::configure(const IniSection &section)
{
    std::vector<ReplacementMapping> mappings = m_mappings;
    for (const IniSetting setting : section)
    {
        const std::string_view key = setting.name();
        if (key.size() < 6 || key.size() > 8 || (key[0] != 'U' && key[0] != 'u') || key[1] != '+')
        {
            return false;
        }
        CodePoint                    scalar{};
        const std::from_chars_result parsed = std::from_chars(key.data() + 2, key.data() + key.size(), scalar, 16);
        if (parsed.ec != std::errc{} || parsed.ptr != key.data() + key.size() || encode_utf8_scalar(scalar).empty())
        {
            return false;
        }
        std::string text = setting.value();
        if (!valid_utf8(text))
        {
            return false;
        }
        auto entry = std::lower_bound(mappings.begin(), mappings.end(), scalar,
                                      [](const ReplacementMapping &m, CodePoint cp) { return m.first < cp; });
        if (entry != mappings.end() && entry->first == scalar)
        {
            entry->second = std::move(text);
        }
        else
        {
            mappings.insert(entry, {scalar, std::move(text)});
        }
    }
    m_mappings = std::move(mappings);
    return true;
}

std::optional<std::string_view> UnicodeSubstitutionProfile::replacement(CodePoint scalar) const
{
    const auto entry = std::lower_bound(m_mappings.begin(), m_mappings.end(), scalar,
                                        [](const ReplacementMapping &m, CodePoint cp) { return m.first < cp; });
    return entry != m_mappings.end() && entry->first == scalar ? std::optional<std::string_view>{entry->second}
                                                               : std::nullopt;
}
