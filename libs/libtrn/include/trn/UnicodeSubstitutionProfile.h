/* trn/UnicodeSubstitutionProfile.h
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
#ifndef TRN_UNICODE_SUBSTITUTION_PROFILE_H
#define TRN_UNICODE_SUBSTITUTION_PROFILE_H

#include <trn/utf.h>

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

class IniSection;

using ReplacementMapping = std::pair<CodePoint, std::string>;

class UnicodeSubstitutionProfile
{
public:
    // Overlay a section atomically. Later entries for a scalar take precedence.
    bool                            configure(const IniSection &section);
    std::optional<std::string_view> replacement(CodePoint scalar) const;

private:
    std::vector<ReplacementMapping> m_mappings;
};

#endif
