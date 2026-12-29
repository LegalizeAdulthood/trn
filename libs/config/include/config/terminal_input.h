// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#pragma once

#include <chrono>

struct TerminalInputResult
{
    int  count{};
    bool timed_out{};
};

TerminalInputResult read_terminal_input(char *buffer, int size, std::chrono::seconds timeout);
bool                terminal_input_pending();
