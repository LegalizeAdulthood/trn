/* trn/VirtualGroupBuilder.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_VIRTUAL_GROUP_BUILDER_H
#define TRN_VIRTUAL_GROUP_BUILDER_H

#include <trn/UniversalItem.h>

#include <string_view>

using UniversalGroupVisitor = int (*)(std::string_view);
using UniversalInputPending = bool (*)();

struct VirtualGroupBuilder
{
    void virt_pass(UniversalGroupVisitor visit_group, UniversalInputPending input_is_pending);
    void virt_pass(UniversalGroupVisitor visit_group);
    void virt_pass();

    // TODO: private
    void add_virtual_group(std::string_view grpname);
    void vg_add_article(ArticleNum a);
    void vg_add_group();

    bool               virt_pass_needed{};
    UniversalItemIndex current_vg_ui_index{};
    int                min_score{}; // this score is part of the line format, so it is not ifdefed
    bool               use_min_score{};
};

#endif
