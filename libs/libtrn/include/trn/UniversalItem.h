/* trn/UniversalItem.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_UNIVERSAL_ITEM_H
#define TRN_UNIVERSAL_ITEM_H

#include <config/typedef.h>
#include <trn/enum-flags.h>
#include <trn/help.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

using UniversalItemIndex = int;

enum UniversalItemState
{
    UIS_NORMAL,
    UIS_DESELECTED
};

struct UniversalGroupMaskData
{
    std::string title;
    std::string mask_list;
};

struct UniversalConfigFileData
{
    std::string title;
    std::string fname;
    std::string label;
};

struct UniversalVirtualArticle
{
    std::string ng;
    std::string id;
    std::string from;
    std::string subj;
    ArticleNum  num;
};

// virtual/merged group flags (UNIV_VIRT_GROUP.flags)
enum VirtualGroupFlags : std::uint8_t
{
    UF_VG_NONE = 0x00,
    UF_VG_MIN_SCORE = 0x01, // articles use minimum score
    UF_VG_MAX_SCORE = 0x02  // articles use maximum score
};
DECLARE_FLAGS_ENUM(VirtualGroupFlags, std::uint8_t);

struct UniversalVirtualGroup
{
    std::string       ng;
    int               min_score;
    int               max_score;
    VirtualGroupFlags flags;
};

struct UniversalNewsgroup
{
    std::string ng;
};

struct UniversalTextFile
{
    std::filesystem::path fname;
};

struct UniversalDebugData
{
    std::string text;
};

struct UniversalNoData
{
};

struct UniversalTextPlaceholder
{
};

using UniversalData = std::variant<UniversalNoData, UniversalTextPlaceholder, UniversalNewsgroup,
                                   UniversalGroupMaskData, UniversalVirtualArticle, UniversalConfigFileData,
                                   UniversalVirtualGroup, UniversalTextFile, HelpLocation, UniversalDebugData>;

// selector flags
enum UniversalItemFlags
{
    UF_NONE = 0x00,
    UF_SEL = 0x01,
    UF_DEL = 0x02,
    UF_DEL_SEL = 0x04,
    UF_INCLUDED = 0x10,
    UF_EXCLUDED = 0x20
};
DECLARE_FLAGS_ENUM(UniversalItemFlags, int);

struct UniversalItem
{
    int                            m_num{};             // natural order (for sort)
    UniversalItemFlags             m_flags{UF_NONE};    // for selector
    UniversalItemState             m_state{UIS_NORMAL}; // current selector state
    std::string                    m_desc;              // default description
    int                            m_score{};
    UniversalData                  m_data{UniversalNoData{}}; // describes the object
    UniversalNewsgroup            &group();
    const UniversalNewsgroup      &group() const;
    UniversalVirtualGroup         &vgroup();
    const UniversalVirtualGroup   &vgroup() const;
    UniversalVirtualArticle       &article();
    const UniversalVirtualArticle &article() const;
    UniversalConfigFileData       &config_file();
    const UniversalConfigFileData &config_file() const;
    UniversalGroupMaskData        &group_mask();
    const UniversalGroupMaskData  &group_mask() const;
    UniversalTextFile             &text_file();
    const UniversalTextFile       &text_file() const;
    std::string                   &debug_string();
    const std::string             &debug_string() const;
    HelpLocation                  &help_location();
    HelpLocation                   help_location() const;
    std::string                    univ_article_desc() const;
    std::string_view               univ_key_help_mode_str() const;
};

using UniversalItemList = std::vector<UniversalItem>;

#endif
