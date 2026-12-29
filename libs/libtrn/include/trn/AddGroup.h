/* trn/AddGroup.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_ADD_GROUP_H
#define TRN_ADD_GROUP_H

#include <config/typedef.h>
#include <trn/enum-flags.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

struct DataSource;

enum AddGroupFlags : std::uint8_t
{
    AGF_NONE = 0x00,
    AGF_SEL = 0x01,
    AGF_DEL = 0x02,
    AGF_DEL_SEL = 0x04,
    AGF_INCLUDED = 0x10,
    AGF_EXCLUDED = 0x20
};
DECLARE_FLAGS_ENUM(AddGroupFlags, std::uint8_t);

struct AddGroup
{
    DataSource   *m_data_src;
    ArticleNum    m_to_read; // number of articles to be read (for sorting)
    NewsgroupNum  m_num;     // a possible sort order for this group
    AddGroupFlags m_flags;
    std::string   m_name;
    int           add_group_perform(std::string_view cmdlst, int output_level);
};

// Zero is the sentinel; other values identify insertion slots until clear().
enum class AddGroupIndex : std::size_t
{
    NONE
};

#endif
