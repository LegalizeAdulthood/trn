/* trn/ScoreRules.h
 *
 */
// This file Copyright 1992 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_SCORE_RULES_H
#define TRN_SCORE_RULES_H

#include <string>
#include <string_view>
#include <vector>

class CompiledRegex;

struct ScoreFileEntry
{
    int            head_type; // header # (see trn/head.h)
    int            score;     // score change
    std::string    str1;      // first string part
    std::string    str2;      // second string part
    CompiledRegex *compex;    // regular expression ptr
    char           flags;     // 1: regex is valid
                              // 2: rule has been applied to the current article.
                              // 4: use faster rule checking  (later)
                              //
};
// note that negative header #s are used to indicate special entries...

struct ScoreRules
{
    enum class ExcludeResult
    {
        REMOVED,
        NOT_INCLUDED,
        INCOMPLETE
    };

    void          free_patterns();
    void          clear_lists();
    void          append(ScoreFileEntry entry);
    void          begin_file(std::string_view filename, int level);
    void          end_file(std::string_view filename, int level);
    ExcludeResult exclude_file(std::string_view fname);

    // TODO: private
    void grow();
    int  check_extra_headers(std::string_view head);
    void add_extra_header(std::string_view head);
    int  match(const std::string &text, int ind);

    std::vector<ScoreFileEntry> entries;       // array of entries
    int                         num_entries{}; // # of entries
    std::vector<std::string>    extra_headers;
    bool                        has_extra_headers{};
    bool                        new_author_active{}; // if true, new_author is active
    int                         new_author{};        // bonus score given to a new (unscored) author
    bool                        reply_active{};      // if true, reply_score is active
    int                         reply_score{};       // score amount added to an article reply
};

#endif
