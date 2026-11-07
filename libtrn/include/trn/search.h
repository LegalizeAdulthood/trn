/* trn/search.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_SEARCH_H
#define TRN_SEARCH_H

#include <trn/CompiledRegex.h>
#include <trn/RegexTranslation.h>

#include <cstddef>
#include <string_view>

struct RegexExecution
{
    int              err{};
    const char      *first_character{};
    CompiledRegex   &regex;
    RegexTranslation translation{};

    std::size_t find(std::string_view text);

private:
    bool advance(const char *lp, const char *ep);
};

void        search_init();

#endif
