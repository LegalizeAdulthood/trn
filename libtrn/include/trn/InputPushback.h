/* trn/InputPushback.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_INPUT_PUSHBACK_H
#define TRN_INPUT_PUSHBACK_H

#include <config/common.h>

#ifdef HAS_TERMLIB

struct InputPushback
{
    void push(char_int c);
    int  take(char *addr);
    void clear();

    char circle_buf[PUSH_SIZE]{};
    int  next_in{};
    int  next_out{};
};

#endif // HAS_TERMLIB

#endif
