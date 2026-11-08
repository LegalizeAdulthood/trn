/* trn/scorefile.h
 *
 */
// This file Copyright 1992 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_SCOREFILE_H
#define TRN_SCOREFILE_H

#include <trn/head.h>
#include <trn/ScoreFileCache.h>
#include <trn/ScoreRules.h>

#include <array>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

class CompiledRegex;

#define DEFAULT_SCOREDIR "%+/scores"

extern ScoreRules g_score_rules;

// for cached score rules
extern ScoreFileCache g_score_cache;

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

extern ScoreRuleCompiler g_score_compiler;

extern int  g_sf_score_verbose; // when true, the scoring routine prints lots of info...
extern bool g_sf_verbose;       // if true print more stuff while loading

void sf_init();
void sf_clean();

int   sf_score(ArticleNum a);
void  sf_append(std::string_view line);
void  sf_edit_file(std::string_view filespec);

#endif
