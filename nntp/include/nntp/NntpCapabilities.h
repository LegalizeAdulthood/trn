/* nntp/NntpCapabilities.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_NNTP_CAPABILITIES_H
#define TRN_NNTP_CAPABILITIES_H

#include <map>
#include <string>
#include <string_view>
#include <vector>

class NntpCapabilities
{
public:
    // True only after a complete CAPABILITIES response.
    bool available{};

    void add(std::string_view line);
    bool has(std::string_view capability) const;
    bool has(std::string_view capability, std::string_view argument) const;

private:
    std::map<std::string, std::vector<std::string>> m_entries;
};

#endif
