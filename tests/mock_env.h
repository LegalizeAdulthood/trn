// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_MOCK_ENV_H
#define TRN_MOCK_ENV_H

#include <config/common.h>
#include <config/env.h>
#include <support/MockEnvironment.h>
#include <util/env-internal.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdlib>
#include <list>
#include <optional>
#include <string>

#ifdef USE_WINDOWS_ENVIRONMENT_NAMES
#define HOMEDRIVE "HOMEDRIVE"
#define HOMEPATH "HOMEPATH"
#define USERNAME "USERNAME"
#else
#define HOMEDRIVE nullptr
#define HOMEPATH nullptr
#define USERNAME nullptr
#endif

#endif
