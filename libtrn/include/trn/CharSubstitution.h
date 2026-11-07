/* trn/CharSubstitution.h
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
#ifndef TRN_CHAR_SUBSTITUTION_H
#define TRN_CHAR_SUBSTITUTION_H

#include <config/config2.h>
#include <trn/UnicodeSubstitutionProfile.h>

#include <string>
#include <string_view>

// Inputs are complete UTF-8 views. Invalid bytes become U+FFFD, one byte at a time.
// TeX prefixes may span calls on this instance; finish flushes a trailing prefix.
class CharSubstitution
{
public:
    explicit CharSubstitution(char_int mode);
    CharSubstitution(char_int mode, const UnicodeSubstitutionProfile &profile);

    std::string substitute(std::string_view input);
    std::string finish();

private:
    char_int                   m_mode;
    char                       m_tex_prefix{};
    UnicodeSubstitutionProfile m_unicode_profile;
};

#endif
