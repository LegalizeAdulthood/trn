/* trn/InterpolationContext.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_INTERPOLATION_CONTEXT_H
#define TRN_INTERPOLATION_CONTEXT_H

#include <trn/CompiledRegex.h>

#include <string>
#include <string_view>

struct InterpolationContext
{
    void        init();
    std::string do_interp(std::string_view &pattern, std::string_view stoppers, std::string_view cmd);

    CompiledRegex cond_compex;
    std::string   last_input;
    int           interp_counter{};
};

#endif
