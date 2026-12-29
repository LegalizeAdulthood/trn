/* trn/MimeCapRegistry.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_MIME_CAP_REGISTRY_H
#define TRN_MIME_CAP_REGISTRY_H

#include <trn/enum-flags.h>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

enum MimeCapFlags : std::uint8_t
{
    MCF_NONE = 0x00,
    MCF_NEEDS_TERMINAL = 0x01,
    MCF_COPIOUS_OUTPUT = 0x02
};
DECLARE_FLAGS_ENUM(MimeCapFlags, std::uint8_t);

struct MimeCapEntry
{
    std::string  content_type;
    std::string  command;
    std::string  test_command;
    std::string  description;
    MimeCapFlags flags{};
};

using MimeExecutor = std::function<int(std::string_view shell, std::string_view cmd)>;

struct MimeCapRegistry
{
    void          set_executor(MimeExecutor executor);
    void          read_mimecap(std::string_view mcname);
    int           exec(std::string_view cmd);
    MimeCapEntry *find(std::string_view contenttype, MimeCapFlags skip_flags);
    void          init();
    void          final();

    std::vector<MimeCapEntry> entries;
    MimeExecutor              executor;
};

#endif
