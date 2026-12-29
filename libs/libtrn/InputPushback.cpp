/* InputPushback.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/InputPushback.h>

#include <config/config.h>
#include <trn/final.h>

#include <fmt/format.h>

#ifdef HAS_TERMLIB

void InputPushback::push(char_int c)
{
    next_out--;
    if (next_out < 0)
    {
        next_out = PUSH_SIZE - 1;
    }
    if (next_out == next_in)
    {
        fmt::print("\npushback buffer overflow\n");
        sig_catcher(0);
    }
    circle_buf[next_out] = c;
}

int InputPushback::take(char *addr)
{
    *addr = circle_buf[next_out++];
    next_out %= PUSH_SIZE;
    return 1;
}

void InputPushback::clear()
{
    next_out = next_in; // empty circle_buf
}

#endif // HAS_TERMLIB
