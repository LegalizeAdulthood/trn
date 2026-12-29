/* Newsrc.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/Newsrc.h>

#include <fmt/format.h>

#include <array>
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <system_error>

namespace fs = std::filesystem;

void Newsrc::mark_changed()
{
    flags |= RF_RC_CHANGED;
}

bool Newsrc::refresh_backup() const
{
    const std::unique_ptr<std::FILE, decltype(&std::fclose)> source{std::fopen(name.string().c_str(), "rb"),
                                                                    std::fclose};
    if (!source)
    {
        return false;
    }

    fs::path   staged;
    std::FILE *backup{};
    for (unsigned sequence = 0; backup == nullptr; ++sequence)
    {
        staged = old_name;
        staged += fmt::format(".trn-refresh.{}", sequence);
        backup = std::fopen(staged.string().c_str(), "wbx");
        if (backup == nullptr && errno != EEXIST)
        {
            return false;
        }
    }

    bool                   copied = true;
    std::array<char, 8192> buffer;
    while (const std::size_t count = std::fread(buffer.data(), 1, buffer.size(), source.get()))
    {
        if (std::fwrite(buffer.data(), 1, count, backup) != count)
        {
            copied = false;
            break;
        }
    }
    copied = copied && !std::ferror(source.get()) && !std::ferror(backup);

    std::error_code error;
    if (std::fclose(backup) == 0 && copied)
    {
        using fs::perms;
        constexpr perms read_write = perms::owner_read | perms::owner_write | perms::group_read | perms::group_write |
                                     perms::others_read | perms::others_write;
        const perms     original = fs::status(name, error).permissions();
        if (!error && original != perms::unknown)
        {
            fs::permissions(staged, original & read_write, error);
        }

        fs::rename(staged, old_name, error);
        if (!error)
        {
            return true;
        }
    }

    fs::remove(staged, error);
    return false;
}

bool Newsrc::commit_staged_write()
{
    std::error_code error;
    fs::rename(new_name, name, error);
    if (error)
    {
        return false;
    }
    flags &= ~RF_RC_CHANGED;
    return true;
}
