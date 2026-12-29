/* UniversalMenuContext.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/UniversalMenuContext.h>

#include <algorithm>
#include <cassert>
#include <cctype>
#include <charconv>
#include <config/common.h>
#include <config/env.h>
#include <config/string_case_compare.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fmt/format.h>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <trn/cache.h>
#include <trn/final.h>
#include <trn/head.h>
#include <trn/help.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rcstuff.h>
#include <trn/rt-page.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/score.h>
#include <trn/string-algos.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/univ.h>
#include <trn/url.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>
#include <utility>

namespace fs = std::filesystem;

UniversalItem *UniversalMenuContext::first_item()
{
    return items.empty() ? nullptr : &items.front();
}

UniversalItem *UniversalMenuContext::last_item()
{
    return items.empty() ? nullptr : &items.back();
}

UniversalItem *UniversalMenuContext::next_item(const UniversalItem *item)
{
    const std::size_t pos = position(item);
    return pos + 1 < items.size() ? &items[pos + 1] : nullptr;
}

UniversalItem *UniversalMenuContext::prev_item(const UniversalItem *item)
{
    const std::size_t pos = position(item);
    return pos > 0 && pos < items.size() ? &items[pos - 1] : nullptr;
}

UniversalItem *UniversalMenuContext::item(UniversalItemIndex item_index)
{
    const std::size_t pos = position(item_index);
    return pos < items.size() ? &items[pos] : nullptr;
}

std::size_t UniversalMenuContext::position(const UniversalItem *item)
{
    if (item == nullptr)
    {
        return items.size();
    }
    for (std::size_t position = 0; position < items.size(); ++position)
    {
        if (&items[position] == item)
        {
            return position;
        }
    }
    return items.size();
}

std::size_t UniversalMenuContext::position(UniversalItemIndex item_index)
{
    if (!item_index)
    {
        return items.size();
    }
    for (std::size_t position = 0; position < items.size(); ++position)
    {
        if (items[position].m_num == item_index)
        {
            return position;
        }
    }
    return items.size();
}

std::optional<std::size_t> UniversalMenuContext::erase(UniversalItemIndex item_index)
{
    const std::size_t item_position = position(item_index);
    if (item_position == items.size())
    {
        return std::nullopt;
    }
    items.erase(items.begin() + static_cast<UniversalItemList::difference_type>(item_position));
    return item_position;
}

void UniversalMenuContext::open()
{
    items.clear();
    ng_names.clear();
    vg_names.clear();
    g_sel_page.page_univ_index = {};
    g_sel_page.next_univ_index = {};
    fname.clear();
    title.clear();
    label.clear();
    tmp_file.clear();
    g_vg_builder.virt_pass_needed = false;
    g_vg_builder.current_vg_ui_index = {};
    level++;
}

void UniversalMenuContext::close()
{
    items.clear();
    if (!tmp_file.empty())
    {
        std::error_code error;
        fs::remove(tmp_file, error);
        tmp_file.clear();
    }
    fname.clear();
    title.clear();
    label.clear();
    ng_names.clear();
    vg_names.clear();
    g_sel_page.page_univ_index = {};
    g_sel_page.next_univ_index = {};
    g_vg_builder.current_vg_ui_index = {};
    level--;
}

UniversalItem *UniversalMenuContext::add(UniversalData data, std::string_view desc)
{
    UniversalItem &node = items.emplace_back();

    node.m_flags = UF_NONE;
    node.m_desc.assign(desc);
    node.m_state = UIS_NORMAL;
    node.m_num = item_counter++;
    node.m_score = 0; // consider other default scores?
    node.m_data = std::move(data);

    return &node;
}

void UniversalMenuContext::add_group(std::string_view desc, std::string_view grpname)
{
    if (grpname.empty())
    {
        return;
    }
    // later check grpname for bad things?

    const std::string group_name{grpname};

    if (ng_names.find(group_name) != ng_names.end())
    {
        // group was already added
        // perhaps it is marked as deleted?
        for (UniversalItem &item : items)
        {
            const UniversalNewsgroup *newsgroup = std::get_if<UniversalNewsgroup>(&item.m_data);
            if (newsgroup == nullptr)
            {
                continue;
            }
            if (item.m_state == UIS_DESELECTED && newsgroup->ng == group_name)
            {
                // undelete the newsgroup
                item.m_state = UIS_NORMAL;
            }
        }
        return;
    }
    ng_names.insert(group_name);
    add(UniversalNewsgroup{group_name}, desc);
}

void UniversalMenuContext::add_virtual_group(UniversalVirtualGroup group)
{
    const std::string &group_name = group.ng;
    if (vg_names.find(group_name) != vg_names.end())
    {
        // group was already added
        // perhaps it is marked as deleted?
        for (UniversalItem &item : items)
        {
            const UniversalVirtualGroup *vgroup = std::get_if<UniversalVirtualGroup>(&item.m_data);
            if (vgroup == nullptr)
            {
                continue;
            }
            if (item.m_state == UIS_DESELECTED && vgroup->ng == group_name)
            {
                // undelete the newsgroup
                item.m_state = UIS_NORMAL;
            }
        }
        return;
    }
    vg_names.insert(group_name);
    add(std::move(group), {});
}

void UniversalMenuContext::sort()
{
    if (items.size() <= 1)
    {
        return;
    }

    switch (g_sel.sort)
    {
    case SS_SCORE:
        std::sort(items.begin(), items.end(),
                  [](const UniversalItem &left, const UniversalItem &right)
                  {
                      if (left.m_score != right.m_score)
                      {
                          return g_sel.direction > 0 ? left.m_score > right.m_score : left.m_score < right.m_score;
                      }
                      return g_sel.direction > 0 ? left.m_num < right.m_num : left.m_num > right.m_num;
                  });
        break;

    case SS_NATURAL:
    default:
        std::sort(items.begin(), items.end(), [](const UniversalItem &left, const UniversalItem &right)
                  { return g_sel.direction > 0 ? left.m_num < right.m_num : left.m_num > right.m_num; });
        break;
    }
}
