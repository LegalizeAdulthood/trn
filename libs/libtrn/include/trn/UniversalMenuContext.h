/* trn/UniversalMenuContext.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_UNIVERSAL_MENU_CONTEXT_H
#define TRN_UNIVERSAL_MENU_CONTEXT_H

#include <trn/UniversalItem.h>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>

using UniversalNameSet = std::unordered_set<std::string>;

struct UniversalMenuContext
{
    UniversalItem *first_item();
    UniversalItem *last_item();
    UniversalItem *next_item(const UniversalItem *item);
    UniversalItem *prev_item(const UniversalItem *item);
    UniversalItem *item(UniversalItemIndex item_index);
    void           sort();
    void           close();

    void add_virtual_group(UniversalVirtualGroup group);
    // Returns the continuation position if erased; retains remembered names.
    std::optional<std::size_t> erase(UniversalItemIndex item_index);

    // TODO: private
    void           open();
    std::size_t    position(const UniversalItem *item);
    std::size_t    position(UniversalItemIndex item_index);
    UniversalItem *add(UniversalData data, std::string_view desc);
    void           add_group(std::string_view desc, std::string_view grpname);

    UniversalItemList items;
    UniversalNameSet  ng_names;
    UniversalNameSet  vg_names;
    std::string       fname;    // current filename (may be empty)
    std::string       label;    // current label (may be empty)
    std::string       title;    // title of current level
    std::string       tmp_file; // temp. file (may be empty)
    int               level{};  // How deep are we in the tree?
    int               item_counter{1};
};

#endif
