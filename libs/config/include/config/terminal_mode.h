// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#pragma once

enum class TtyOutputSpeed
{
    BELOW_4800,
    AT_LEAST_4800,
    AT_LEAST_9600
};

struct TtySettings
{
    char           erase_char{};
    char           kill_char{};
    bool           hardware_tabs{};
    TtyOutputSpeed output_speed{};
    int            padding_rate{960};
};

extern bool g_bizarre; // Whether the terminal mode needs restoring.

TtySettings tty_settings();
void        cr_mode();
void        no_cr_mode();
void        echo();
void        no_echo();
void        nl();
void        no_nl();
void        save_tty();
void        reset_tty();
void        flush_tty_input();
void        request_refresh();
