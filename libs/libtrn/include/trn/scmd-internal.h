// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_SCMD_INTERNAL_H
#define TRN_SCMD_INTERNAL_H

#include <config/config2.h>

#include <string_view>

// Internal entry points for testing purposes.

bool scmd_match_description_for_test(long ent, std::string_view search_text);
std::string_view scmd_search_error_message_for_test(char command_ch, bool repeated_current);
void scmd_jump_num_for_test(char_int firstchar);

#endif
