// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#pragma once

#include <config/typedef.h>

#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <string_view>

enum class FileAccess
{
    EXISTS,
    WRITE,
    READ_DIRECTORY
};

enum class WriteNewFileResult
{
    WRITTEN,
    EXISTS,
    OPEN_FAILED,
    WRITE_FAILED // The caller owns the incomplete file.
};

bool               can_access(const std::filesystem::path &path, FileAccess access_mode);
WriteNewFileResult write_new_file(const char *path, std::string_view contents);
int                stat_stream(std::FILE *stream, stat_t &status);
void               set_private_file_permissions(const char *path);
void               copy_file_owner_and_permissions(const char *source, const char *destination);

int  open_private_binary_file(const char *path);
void close_file_descriptor(int descriptor);
void read_file_at(int descriptor, long offset, void *buffer, std::size_t size);
void write_file_at(int descriptor, long offset, const void *buffer, std::size_t size);
