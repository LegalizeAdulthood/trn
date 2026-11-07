/* utf-internal.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_UTF_INTERNAL_H
#define TRN_UTF_INTERNAL_H

#include <trn/utf.h>

struct CharsetDesc
{
    const char      *name;
    CharsetType      id;
    const CodePoint *himap;
};

extern const CodePoint s_cp1252_himap[128];
extern const CodePoint s_iso8859_1_himap[128];
extern const CodePoint s_iso8859_15_himap[128];

CharsetType        find_charset(std::string_view s);
const CharsetDesc *find_charset_desc(int id);

#endif
