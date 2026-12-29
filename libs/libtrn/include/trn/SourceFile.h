/* trn/SourceFile.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_SOURCE_FILE_H
#define TRN_SOURCE_FILE_H

#include <cstdio>
#include <ctime>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

struct HashTable;

using SourceLineVisitor = void(std::string_view line);

struct SourceFile
{
    // Borrows line storage until open(), close(), or an append reallocates it.
    struct Line
    {
        std::string *text{};
        long         position{};
    };

    int              open(const std::filesystem::path &filename, std::string_view fetch_cmd, std::string_view server,
                          std::string_view first_line = {});
    std::string_view append(std::string_view line, int key_len);
    void             end_append(const std::filesystem::path &filename);
    void             close();
    Line             lookup(std::string_view key);
    void             visit_lines(const std::function<SourceLineVisitor> &visitor);
    bool             visit_stored_lines(const std::function<SourceLineVisitor> &visitor) const;
    std::string      refetch_description() const;

    bool refetch_due(std::time_t now, bool force) const
    {
        return m_fp && m_refetch_secs && (force || now - m_last_fetch > m_refetch_secs);
    }

    std::FILE               *m_fp; // the file pointer to read the data
    HashTable               *m_hp; // the hash table for the data
    std::vector<std::string> m_lines;
    std::vector<long>        m_line_positions;
    long                     m_recent_cnt;   // # lines/bytes this file might be
    std::time_t              m_last_fetch;   // when the data was last fetched
    std::time_t              m_refetch_secs; // how long before we refetch this file

private:
    std::filesystem::path m_filename;
};

#endif
