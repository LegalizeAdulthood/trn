/* nntp/NntpSession.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_NNTP_SESSION_H
#define TRN_NNTP_SESSION_H

#include <nntp/NNTPLink.h>

#include <ctime>
#include <string>
#include <string_view>

enum NNTPGetsResult
{
    // NGSR: nntp get string result
    NGSR_ERROR = -2,
    NGSR_PARTIAL_LINE = 0,
    NGSR_FULL_LINE = 1,
};

enum class NntpListRowStatus
{
    RECORD,
    TERMINATOR,
    TRANSPORT_FAILURE
};

struct NntpSession
{
    NntpListRowStatus read_list_row(std::string &row);

    NNTPGetsResult gets(std::string &line, int len);
    void           gets_clear_buffer();
    int            command(std::string_view bp);
    int            check();
    void           close(bool send_quit);
    std::string    read_line(error_code_t &ec)
    {
        return link.connection->read_line(ec);
    }
    void write(std::string_view buffer, error_code_t &ec)
    {
        link.connection->write(buffer, ec);
    }
    bool at_list_end(std::string_view s)
    {
        return link.at_list_end(s);
    }

    // TODO: private
    std::string_view response_text();
    void             remember_selection();
    int              unsupported_command(std::string_view command);

    NNTPLink    link{}; // the current server's file handles
    bool        allow_timeout{};
    std::string ser_line;
    std::string last_command;
    std::time_t last_command_diff{};
    std::string gets_line;
};

#endif
