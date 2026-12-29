// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#pragma once

#include <string_view>

enum class ProcessState
{
    RUNNING,
    NOT_RUNNING,
    ACCESS_DENIED,
    UNKNOWN
};

long get_process_id() noexcept;
ProcessState get_process_state(long pid) noexcept;
void signal_process_group(int signal) noexcept;
void write_signal_message(std::string_view message) noexcept;
