/* AddGroupTable.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/AddGroupTable.h>

#include <trn/size_cast.h>

#include <algorithm>

AddGroupIndex AddGroupTable::add(std::string_view name, int to_read, int subscription, DataSource *source)
{
    const auto where =
        std::lower_bound(m_names.begin(), m_names.end(), name,
                         [this](AddGroupIndex index, std::string_view key) { return (*this)[index].m_name < key; });
    if (where != m_names.end() && (*this)[*where].m_name == name)
    {
        return *where;
    }
    const AddGroupIndex index = static_cast<AddGroupIndex>(m_groups.size() + 1);
    const AddGroupFlags flags = subscription == ':' ? AGF_SEL : subscription == '!' ? AGF_DEL : AGF_NONE;
    m_groups.push_back(
        {source, ArticleNum{std::max(to_read, 0)}, NewsgroupNum{size_cast<int>(m_groups)}, flags, std::string{name}});
    m_names.insert(where, index);
    m_positions.push_back(m_order.size());
    m_order.push_back(index);
    return index;
}

void AddGroupTable::clear()
{
    m_groups.clear();
    m_order.clear();
    m_positions.clear();
    m_names.clear();
}

void AddGroupTable::sort(int (*compare)(const AddGroup *, const AddGroup *))
{
    std::sort(m_order.begin(), m_order.end(), [this, compare](AddGroupIndex left, AddGroupIndex right)
              { return compare(&(*this)[left], &(*this)[right]) < 0; });
    for (std::size_t pos = 0; pos != m_order.size(); ++pos)
    {
        m_positions[static_cast<std::size_t>(m_order[pos]) - 1] = pos;
    }
}

AddGroupIndex AddGroupTable::first() const
{
    return m_order.empty() ? AddGroupIndex::NONE : m_order.front();
}

AddGroupIndex AddGroupTable::last() const
{
    return m_order.empty() ? AddGroupIndex::NONE : m_order.back();
}

AddGroupIndex AddGroupTable::next(AddGroupIndex index) const
{
    if (index == AddGroupIndex::NONE)
    {
        return AddGroupIndex::NONE;
    }
    const std::size_t pos = m_positions[static_cast<std::size_t>(index) - 1] + 1;
    return pos == m_order.size() ? AddGroupIndex::NONE : m_order[pos];
}

AddGroupIndex AddGroupTable::prev(AddGroupIndex index) const
{
    if (index == AddGroupIndex::NONE)
    {
        return AddGroupIndex::NONE;
    }
    const std::size_t pos = m_positions[static_cast<std::size_t>(index) - 1];
    return pos == 0 ? AddGroupIndex::NONE : m_order[pos - 1];
}
