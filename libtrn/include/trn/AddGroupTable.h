/* trn/AddGroupTable.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_ADD_GROUP_TABLE_H
#define TRN_ADD_GROUP_TABLE_H

#include <trn/AddGroup.h>

#include <cstddef>
#include <string_view>
#include <vector>

class AddGroupTable
{
public:
    AddGroupIndex add(std::string_view name, int to_read, int subscription, DataSource *source);
    void          clear();
    void          sort(int (*compare)(const AddGroup *, const AddGroup *));
    bool          empty() const
    {
        return m_groups.empty();
    }
    std::size_t size() const
    {
        return m_groups.size();
    }
    AddGroup &operator[](AddGroupIndex index)
    {
        return m_groups[static_cast<std::size_t>(index) - 1];
    }
    const AddGroup &operator[](AddGroupIndex index) const
    {
        return m_groups[static_cast<std::size_t>(index) - 1];
    }
    const std::vector<AddGroupIndex> &indices() const
    {
        return m_order;
    }
    AddGroupIndex first() const;
    AddGroupIndex last() const;
    AddGroupIndex next(AddGroupIndex index) const;
    AddGroupIndex prev(AddGroupIndex index) const;

private:
    std::vector<AddGroup>      m_groups;
    std::vector<AddGroupIndex> m_order;
    std::vector<std::size_t>   m_positions;
    std::vector<AddGroupIndex> m_names;
};

#endif
