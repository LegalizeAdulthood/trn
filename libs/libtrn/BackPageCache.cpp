/* BackPageCache.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/BackPageCache.h>

#include <config/common.h>
#include <config/file_access.h>
#include <trn/final.h>
#include <util/util2.h>

#include <fmt/format.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>

namespace fs = std::filesystem;

void BackPageCache::init()
{
    final();
    const std::string vary_name = file_exp(VIRTUAL_ARRAY_FILE);
    vary_fd = open_private_binary_file(vary_name.c_str());
    std::error_code error;
    fs::remove(vary_name, error);
    if (vary_fd < 0)
    {
        fmt::print("Can't open {}\n", vary_name);
        sig_catcher(0);
    }
}

void BackPageCache::final()
{
    if (vary_fd >= 0)
    {
        close_file_descriptor(vary_fd);
        vary_fd = -1;
    }
    old_offset = -1;
    std::fill_n(vary_buf, VARY_SIZE, ArticlePosition{});
#ifdef DEBUG
    max_index = -1;
#endif
}

// virtual array read

ArticlePosition BackPageCache::vary_read(ArticleLine index)
{
    int  sub_index;
    long offset;

#ifdef DEBUG
    if (index > max_index)
    {
        fmt::print("vrdary({}) > {}\n", index.value_of(), max_index);
        return ArticlePosition{};
    }
#endif
    if (index < 0)
    {
        return ArticlePosition{};
    }
    sub_index = index.value_of() % VARY_SIZE;
    offset = (index.value_of() - sub_index) * sizeof(vary_buf[0]);
    if (offset != old_offset)
    {
        if (old_offset >= 0)
        {
#ifndef lint
            write_file_at(vary_fd, old_offset, vary_buf, sizeof(vary_buf));
#endif // lint
        }
#ifndef lint
        read_file_at(vary_fd, offset, vary_buf, sizeof(vary_buf));
#endif // lint
        old_offset = offset;
    }
    return vary_buf[sub_index];
}

// write to virtual array
void BackPageCache::vary_write(ArticleLine index, ArticlePosition value)
{
    int  sub_index;
    long offset;

#ifdef DEBUG
    if (index < 0)
    {
        fmt::print("vwtary({})\n", index.value_of());
    }
    if (!index && value >= 0)
    {
        max_index = 0;
    }
    if (index > max_index)
    {
        if (index != max_index + 1)
        {
            fmt::print("index skipped {}-{}\n", max_index + 1, index.value_of() - 1);
        }
        max_index = index.value_of();
    }
#endif
    sub_index = index.value_of() % VARY_SIZE;
    offset = (index.value_of() - sub_index) * sizeof(vary_buf[0]);
    if (offset != old_offset)
    {
        if (old_offset >= 0)
        {
#ifndef lint
            write_file_at(vary_fd, old_offset, vary_buf, sizeof(vary_buf));
#endif // lint
        }
#ifndef lint
        read_file_at(vary_fd, offset, vary_buf, sizeof(vary_buf));
#endif // lint
        old_offset = offset;
    }
    vary_buf[sub_index] = value;
}
