/* SearchPattern.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/SearchPattern.h>

#include <config/env.h>

void SearchPattern::compile_from_env_var(std::string_view var)
{
    text = get_env_var(var);
    if (!text.empty())
    {
        compex.compile(text, true, true);
    }
}

bool SearchPattern::matches(std::string_view line)
{
    return !text.empty() && compex.execute(line);
}
