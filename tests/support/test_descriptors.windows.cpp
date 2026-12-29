// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <support/test_descriptors.h>

#include <fcntl.h>
#include <io.h>

namespace trn::testing
{

int make_test_pipe(int *descriptors)
{
    return _pipe(descriptors, 4096, _O_BINARY);
}

int stream_descriptor(std::FILE *stream)
{
    return _fileno(stream);
}

int duplicate_descriptor(int descriptor)
{
    return _dup(descriptor);
}

int redirect_descriptor(int source, int destination)
{
    return _dup2(source, destination);
}

int close_descriptor(int descriptor)
{
    return _close(descriptor);
}

bool read_descriptor(int descriptor, char &byte)
{
    return _read(descriptor, &byte, 1) == 1;
}

std::ptrdiff_t write_descriptor(int descriptor, std::string_view contents)
{
    return _write(descriptor, contents.data(), static_cast<unsigned int>(contents.size()));
}

} // namespace trn::testing
