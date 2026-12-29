// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#pragma once

#include <cstddef>
#include <cstdio>
#include <string_view>

namespace trn::testing
{

int            make_test_pipe(int *descriptors);
int            stream_descriptor(std::FILE *stream);
int            duplicate_descriptor(int descriptor);
int            redirect_descriptor(int source, int destination);
int            close_descriptor(int descriptor);
bool           read_descriptor(int descriptor, char &byte);
std::ptrdiff_t write_descriptor(int descriptor, std::string_view contents);

} // namespace trn::testing
