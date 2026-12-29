// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#pragma once

#include <string>
#include <string_view>

enum class TermCapsStatus
{
    LOADED,
    NO_ENTRY,
    NO_DATABASE
};

struct TermCaps
{
    std::string backspace;
    std::string up;
    std::string carriage_return;
    std::string bell;
    std::string clear_screen;
    std::string erase_eol;
    std::string enter_display;
    std::string exit_display;
    std::string enter_keypad;
    std::string exit_keypad;
    std::string motion;
    std::string home;
    std::string insert_line;
    std::string clear_rest;
    std::string standout_start;
    std::string standout_end;
    std::string underline_start;
    std::string underline_end;
    std::string underline_char;
    int         lines{};
    int         columns{};
    char        pad_char{};
    bool        auto_margin{};
    bool        newline_glitch{};
    bool        underline_glitch{};
};

struct TermArrowKeys
{
    std::string up;
    std::string down;
    std::string left;
    std::string right;
};

enum class TermSizeSource
{
    STDIN,
    STDOUT
};

// A zero dimension is unavailable.
struct TermSize
{
    int rows{};
    int columns{};
};

TermCapsStatus load_term_caps(TermCaps &caps);
TermSize       get_term_size(TermSizeSource source);
TermArrowKeys  term_arrow_keys();
std::string    tgoto_string(std::string_view sequence, int x, int y);
void           put_term_sequence(const char *sequence, int lines, int (*output)(int));
