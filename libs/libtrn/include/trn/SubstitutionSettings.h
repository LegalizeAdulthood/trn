/* trn/SubstitutionSettings.h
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
#ifndef TRN_SUBSTITUTION_SETTINGS_H
#define TRN_SUBSTITUTION_SETTINGS_H

#include <config/config2.h>
#include <trn/UnicodeSubstitutionProfile.h>

#include <string>
#include <string_view>

struct SubstitutionSettings
{
    char        current_mode();
    void        reset_mode();
    void        set_mode(char mode);
    void        next_mode();
    std::string current_char_subst();
    // Substitute one line, including its first newline, with fresh instance state.
    std::string subst(std::string_view input, char_int subst);

    // TODO: private
    void normalize_mode();

    // Conversions are: plain, ISO->USascii, TeX->ISO, ISO->USascii monospaced
    std::string                charsets{"patm"};
    std::string::size_type     index{std::string::npos};
    UnicodeSubstitutionProfile unicode_substitutions;
};

#endif
