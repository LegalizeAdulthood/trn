/* ArticleInput.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/ArticleInput.h>

ArticlePosition ArticleInput::ftell_art()
{
    return ArticlePosition{std::ftell(fp)};
}
