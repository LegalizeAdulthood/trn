/* trn/opt.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_OPT_H
#define TRN_OPT_H

#include <trn/CompiledRegex.h>
#include <trn/enum-flags.h>
#include <trn/head.h>
#include <trn/init.h>
#include <trn/OptionEditSession.h>

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

extern OptionEditSession g_opt_edit;

using OptionValueList = std::vector<std::optional<std::string>>;

extern CompiledRegex g_opt_compex;
extern std::string   g_ini_file;
extern OptionValueList g_option_def_vals;
extern OptionValueList g_option_saved_vals;

void        opt_init(int argc, char *argv[], TermCapScratchBuffer &tcbuf);
void        opt_final();
void                            load_options(const std::filesystem::path &filename, bool bleat = false);
void        set_options(const OptionDraft &draft);
void        set_option(OptionIndex num, std::string_view s);
void        save_options(const std::filesystem::path &filename);
std::string option_value(OptionIndex num);
std::string quote_string(std::string_view val);
void        cwd_check();

inline const char *yes_or_no(bool v)
{
    return v ? "yes" : "no";
}

#endif
