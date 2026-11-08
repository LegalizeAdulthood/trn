/* scorefile-private.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_SCOREFILE_PRIVATE_H
#define TRN_SCOREFILE_PRIVATE_H

// list of score array markers (in g_header_rules.type field of score entry)
// entry is a file marker.  Score is the file level
enum
{
    SF_FILE_MARK_START = -1,
    SF_FILE_MARK_END = -2,
    // other misc. rules
    SF_KILL_THRESHOLD = -3,
    SF_NEW_AUTHOR = -4,
    SF_REPLY = -5
};

#include <filesystem>
#include <string>
#include <string_view>

bool sf_default_url_get(std::string_view url, const std::filesystem::path &outfile);

std::string sf_cmd_fname(std::string_view s);

#endif
