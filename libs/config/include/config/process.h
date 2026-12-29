// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#pragma once

#include <string_view>

long get_process_id() noexcept;
bool can_signal_process(long pid) noexcept;
void signal_process_group(int signal) noexcept;
void write_signal_message(std::string_view message) noexcept;
