/* trn/ProgressDisplay.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_PROGRESS_DISPLAY_H
#define TRN_PROGRESS_DISPLAY_H

#include <config/typedef.h>

#include <string_view>

enum SpinMode
{
    SPIN_OFF = 0,
    SPIN_POP,
    SPIN_FOREGROUND,
    SPIN_BACKGROUND,
    SPIN_BAR_GRAPH
};

struct ProgressDisplay
{
    bool in_background();
    void set_spin(SpinMode mode);
    void spin(int count);

    char             mark{' '};  // char to put back when we're done spinning
    long             estimate{}; // best guess of how much work there is
    long             todo{};     // the max word to do (might decrease)
    int              count{};    // counter for when to spin
    int              marks{25};  // how many bargraph marks we want
    std::string_view chars;
    int              level{}; // used to allow non-interfering nested spins
    SpinMode         mode{};
    int              place{}; // represents place in chars
    int              pos{};   // the last spinbar position we drew
    ArticleNum       art{};
    ArticlePosition  tell{};
};

#endif
