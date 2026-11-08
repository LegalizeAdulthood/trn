/* scoresave.cpp
 *
 * Saving/restoring scores from a file.
 */
// This file Copyright 1993 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/scoresave.h>

#include <config/common.h>
#include <config/env.h>
#include <trn/cache.h>
#include <trn/ngdata.h>
#include <trn/scan.h>
#include <trn/scanart.h>
#include <trn/score.h>
#include <trn/string-algos.h>
#include <trn/util.h> // several
#include <util/env.h> // get_val
#include <util/util2.h>

#include <fmt/format.h>

#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

SavedScoreStore g_saved_scores{};
