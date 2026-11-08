/* trn/UniversalConfiguration.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_UNIVERSAL_CONFIGURATION_H
#define TRN_UNIVERSAL_CONFIGURATION_H

#include <string>

struct UniversalConfiguration
{
    void startup();
    void redo_file();
    void edit();

    // TODO: private
    std::string edit_new_user_file();

    bool done_startup{};
    bool user_top{}; // if true, the user has loaded their own top univ. config file
};

#endif
