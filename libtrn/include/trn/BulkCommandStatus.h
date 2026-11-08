/* trn/BulkCommandStatus.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_BULK_COMMAND_STATUS_H
#define TRN_BULK_COMMAND_STATUS_H

#include <ctime>
#include <string_view>

struct BulkCommandStatus
{
    void init(int cnt);
    void status(int cnt, int spin);
    int  end(long cnt, std::string_view obj_type);

    int         prior_count{};
    std::time_t prior_now{};
    long        sel{};
    long        start_count{};
    long        missing{};
    int         perform_count{};
    bool        performed_article_loop{};
};

#endif
