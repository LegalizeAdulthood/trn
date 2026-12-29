/* UniversalConfiguration.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/UniversalConfiguration.h>

#include "univ-private.h"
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

void UniversalConfiguration::startup()
{
    // later: make user top file an option or environment variable?
    if (!univ_file_load("%+/univ/top", "Top Level", {}))
    {
        g_univ.open();
        g_univ.title = "Top Level";
        g_univ.fname = "%+/univ/usertop";

        // read in trn default top file
        (void) g_univ_loader.include_file("%X/sitetop"); // pure local
        bool sys_top_load = g_univ_loader.include_file("%X/trn4top");
        bool user_top_load = g_univ_loader.use_file("%+/univ/usertop", {});

        if (!(sys_top_load || user_top_load))
        {
            // last resort--all newsgroups
            g_univ.close();
            univ_mask_load("*", "All Newsgroups");
        }
        if (user_top_load)
        {
            user_top = true;
        }
    }
    else
    {
        user_top = true;
    }
    done_startup = true;
}

void UniversalConfiguration::redo_file()
{
    const std::string tmp_fname = g_univ.fname;
    const std::string tmp_title = g_univ.title;
    const std::string tmp_label = g_univ.label;

    g_univ.close();
    if (g_univ.level)
    {
        (void) univ_file_load(tmp_fname, tmp_title, tmp_label);
    }
    else
    {
        startup();
    }
}

std::string UniversalConfiguration::edit_new_user_file()
{
    const fs::path user_top{file_exp("%+/univ/usertop")};

    // later, create a new user top file, and return its filename.
    // later perhaps ask whether to create or edit current file.
    // note: the user may need to restart in order to use the new file.
    //       (trn could do a univ_redofile, but it may be confusing.)
    //

    // if the file exists, do not create a new one
    std::FILE *fp = std::fopen(user_top.string().c_str(), "r");
    if (fp)
    {
        std::fclose(fp);
        return g_univ.fname; // as if this function was not called
    }

    std::error_code error;
    fs::create_directories(user_top.parent_path(), error);

    fp = std::fopen(user_top.string().c_str(), "w");
    if (!fp)
    {
        fmt::print("Could not create new user file.\n");
        fmt::print("Editing current system file\n");
        (void) get_anything();
        return g_univ.fname;
    }
    fmt::print(fp, "# User Toplevel (Universal Selector)\n");
    std::fclose(fp);
    fmt::print("New User Toplevel file created.\n");
    fmt::print("After editing this file, exit and restart trn to use it.\n");
    (void) get_anything();
    this->user_top = true; // do not overwrite this file
    return user_top.string();
}

// code adapted from edit_kfile in kfile.cpp
void UniversalConfiguration::edit()
{
    std::string filename;

    if (user_top || !(done_startup))
    {
        if (!g_univ.tmp_file.empty())
        {
            filename = g_univ.tmp_file;
        }
        else
        {
            filename = g_univ.fname;
        }
    }
    else
    {
        filename = edit_new_user_file();
    }

    // later consider directory push/pop pair around editing
    (void) edit_file(filename);
}
