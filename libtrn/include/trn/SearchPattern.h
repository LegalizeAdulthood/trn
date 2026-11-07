/* trn/SearchPattern.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_SEARCH_PATTERN_H
#define TRN_SEARCH_PATTERN_H

#include <trn/CompiledRegex.h>

#include <string>
#include <string_view>

struct SearchPattern
{
    void compile_from_env_var(std::string_view var);
    bool matches(std::string_view line);

    std::string   text;
    CompiledRegex compex{};
};

#endif
