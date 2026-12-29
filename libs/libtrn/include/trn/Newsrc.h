/* trn/Newsrc.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_NEWSRC_H
#define TRN_NEWSRC_H

#include <trn/enum-flags.h>

#include <filesystem>

struct DataSource;

enum NewsrcFlags : int
{
    RF_NONE = 0x0000,
    RF_ADD_NEW_GROUPS = 0x0001,
    RF_ADD_GROUPS = 0x0002,
    RF_OPEN = 0x0100,
    RF_ACTIVE = 0x0200,
    RF_RC_CHANGED = 0x0400
};
DECLARE_FLAGS_ENUM(NewsrcFlags, int);

struct Newsrc
{
    void mark_changed();
    bool refresh_backup() const;
    bool commit_staged_write();

    Newsrc               *next;
    DataSource           *data_source;
    std::filesystem::path name;      // the associated newsrc
    std::filesystem::path old_name;  // the backup of the newsrc
    std::filesystem::path new_name;  // our working newsrc file
    std::filesystem::path info_name; // the time/size info file
    std::filesystem::path lock_name; // the lock file we created
    NewsrcFlags           flags;
};

#endif
