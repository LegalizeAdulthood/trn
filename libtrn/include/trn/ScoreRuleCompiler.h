/* trn/ScoreRuleCompiler.h
 *
 */
// This file Copyright 1992 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_SCORE_RULE_COMPILER_H
#define TRN_SCORE_RULE_COMPILER_H

#include <array>
#include <string>
#include <string_view>

class CompiledRegex;

struct ScoreRuleCompiler
{
    // TODO: private
    std::string_view free_form(std::string_view keyword, std::string_view remaining);
    bool             do_command(std::string_view cmd, bool check);
    bool             do_line(std::string_view line, bool check);
    void             do_file(std::string_view fname);

    std::array<std::string, 256> abbr;             // abbreviations
    int                          file_level{};     // how deep are we?
    bool                         pattern_status{}; // should we match by pattern?
    CompiledRegex               *compex{};
};

#endif
