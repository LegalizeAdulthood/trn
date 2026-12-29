/* trn/datasrc.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_DATASRC_H
#define TRN_DATASRC_H

#include <nntp/nntpclient.h>
#include <trn/DataSource.h>
#include <trn/enum-flags.h>
#include <trn/rt-ov.h>
#include <trn/SourceFile.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

enum
{
    DEFAULT_REFETCH_SECS = 4L * 60 * 60 // 4 hours
};

enum
{
    LENGTH_HACK = 5, // Don't bother comparing strings with lengths
                     // that differ by more than this.
    MAX_NG = 9,      // Maximum number of groups to offer.

    DATASRC_IDLE_CHECK_SECS = (5 * 60)
};

extern std::vector<DataSource> g_data_sources;     // all data sources
extern DataSource             *g_data_source;      // the current data source
extern std::string             g_trn_access_text;  //
extern std::string             g_nntp_auth_file;   //
extern std::time_t             g_def_refetch_secs; // -z

void        data_source_init();
void        data_source_finalize();
DataSource *get_data_source(std::string_view name);
void        set_data_source(DataSource *dp);
void        check_data_sources();
int         find_close_match();

inline DataSource *data_source_ptr(std::size_t n)
{
    return n < g_data_sources.size() ? &g_data_sources[n] : nullptr;
}

inline DataSource *data_source_first()
{
    return data_source_ptr(0);
}

inline DataSource *data_source_next(DataSource *p)
{
    const std::size_t n = static_cast<std::size_t>(p - g_data_sources.data()) + 1;
    return data_source_ptr(n);
}

#endif
