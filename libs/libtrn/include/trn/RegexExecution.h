/* trn/RegexExecution.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_REGEX_EXECUTION_H
#define TRN_REGEX_EXECUTION_H

#include <trn/RegexTranslation.h>

#include <cstddef>
#include <string_view>

class CompiledRegex;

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

#endif
