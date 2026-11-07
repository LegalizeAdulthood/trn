/* trn/Multirc.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_MULTIRC_H
#define TRN_MULTIRC_H

#include <trn/enum-flags.h>
#include <trn/Newsrc.h>

#include <string>

enum MultircFlags : int
{
    MF_NONE = 0x0000,
    MF_SEL = 0x0001,
    MF_INCLUDED = 0x0010
};
DECLARE_FLAGS_ENUM(MultircFlags, int);

struct Multirc
{
    bool        use_multirc();
    bool        use_next_multirc();
    bool        use_prev_multirc();
    std::string multirc_name() const;

    Newsrc      *m_first;
    int          m_num;
    MultircFlags m_flags;
};

#endif
