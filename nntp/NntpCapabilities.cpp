/* NntpCapabilities.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <nntp/NntpCapabilities.h>

#include <algorithm>
#include <sstream>

static std::string capability_key(std::string_view value)
{
    std::string key{value};
    for (char &ch : key)
    {
        if (ch >= 'a' && ch <= 'z')
        {
            ch -= 'a' - 'A';
        }
    }
    return key;
}

void NntpCapabilities::add(std::string_view line)
{
    if (line.empty() || !((line.front() >= 'A' && line.front() <= 'Z') || (line.front() >= 'a' && line.front() <= 'z')))
    {
        return;
    }

    std::istringstream input{std::string{line}};
    std::string        token;
    input >> token;
    std::vector<std::string> &arguments = m_entries[capability_key(token)];
    arguments.clear();
    while (input >> token)
    {
        arguments.push_back(token);
    }
}

bool NntpCapabilities::has(std::string_view capability) const
{
    return m_entries.find(capability_key(capability)) != m_entries.end();
}

bool NntpCapabilities::has(std::string_view capability, std::string_view argument) const
{
    const auto entry = m_entries.find(capability_key(capability));
    if (entry == m_entries.end())
    {
        return false;
    }
    const std::string key = capability_key(argument);
    return std::any_of(entry->second.begin(), entry->second.end(),
                       [&key](const std::string &value) { return capability_key(value) == key; });
}
