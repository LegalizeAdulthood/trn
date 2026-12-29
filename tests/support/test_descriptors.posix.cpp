// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <support/test_descriptors.h>

#include <unistd.h>

namespace trn::testing
{

int make_test_pipe(int *descriptors)
{
    return pipe(descriptors);
}

int stream_descriptor(std::FILE *stream)
{
    return fileno(stream);
}

int duplicate_descriptor(int descriptor)
{
    return dup(descriptor);
}

int redirect_descriptor(int source, int destination)
{
    return dup2(source, destination);
}

int close_descriptor(int descriptor)
{
    return close(descriptor);
}

bool read_descriptor(int descriptor, char &byte)
{
    return read(descriptor, &byte, 1) == 1;
}

std::ptrdiff_t write_descriptor(int descriptor, std::string_view contents)
{
    return write(descriptor, contents.data(), contents.size());
}

} // namespace trn::testing
