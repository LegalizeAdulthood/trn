/* RegexTranslation.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 1981,1980 James Gosling
// Copyright (c) 2026, Richard Thomson
#include <trn/RegexTranslation.h>

#include <cctype>

void RegexTranslation::case_fold(bool which)
{
    if (which != folding)
    {
        if (which)
        {
            for (int i = 'A'; i <= 'Z'; i++)
            {
                trans[i] = std::tolower(i);
            }
        }
        else
        {
            for (int i = 'A'; i <= 'Z'; i++)
            {
                trans[i] = i;
            }
        }
        folding = which;
    }
}

void RegexTranslation::init()
{
    for (int i = 0; i < RegexTranslation::ASCSIZ; i++)
    {
        trans[i] = i;
    }
}
