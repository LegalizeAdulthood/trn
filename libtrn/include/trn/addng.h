/* trn/addng.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#ifndef TRN_ADDNG_H
#define TRN_ADDNG_H

#include <config/typedef.h>
#include <trn/AddGroup.h>
#include <trn/enum-flags.h>

#include <cstddef>
#include <cstdint>
#include <string>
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

extern AddGroupTable g_add_groups;
extern bool      g_quick_start;      // -q
extern bool      g_use_add_selector; //

void add_ng_init();
bool find_new_groups();
bool scan_active(bool add_matching);
std::string active_list_pattern();
std::string refine_add_group_list(std::string_view pattern);
void sort_add_groups();

#endif
