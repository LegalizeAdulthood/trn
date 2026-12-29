/* trn/RegexTranslation.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_REGEX_TRANSLATION_H
#define TRN_REGEX_TRANSLATION_H

#include <config/typedef.h>

struct RegexTranslation
{
    enum
    {
        ASCSIZ = 256
    };
    using TranslationTable = Uchar[ASCSIZ];

    TranslationTable trans{};
    bool             folding{};

    void init();

    // TODO: private
    void case_fold(bool which);
};

#endif
