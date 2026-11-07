/* trn/only.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_ONLY_H
#define TRN_ONLY_H

#include <trn/NewsgroupRestrictions.h>

#include <config/common.h>

// TODO: why does this need to be here?
#ifndef NBRA
#include <trn/CompiledRegex.h>
#endif

#include <array>
#include <string>
#include <string_view>

extern NewsgroupRestrictions g_only;
extern char g_empty_only_char;

void only_init();
void end_only();
void pop_only();

#endif
