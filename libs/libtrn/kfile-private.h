/* kfile-private.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_KFILE_PRIVATE_H
#define TRN_KFILE_PRIVATE_H

#include <config/common.h>
#include <trn/kfile.h>

#include <string_view>

inline constexpr std::string_view s_thread_cmd_ltr{"JK,j+S.m"};
inline constexpr std::string_view s_kill_global{KILL_GLOBAL};
inline constexpr std::string_view s_kill_local{KILL_LOCAL};

extern AutoKillFlags s_thread_cmd_flag[];

bool             is_space(char ch);
std::string_view skip_leading_space(std::string_view text);

#endif
