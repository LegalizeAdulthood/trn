/* NntpSession.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <nntp/NntpSession.h>

#include <config/common.h>
#include <config/SigIntHolder.h>
#include <config/string_case_compare.h>
#include <nntp/nntpauth.h>
#include <nntp/nntpclient.h>
#include <nntp/nntpinit.h>
#include <trn/nntp.h>

#include <fmt/format.h>

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>

std::string_view NntpSession::response_text()
{
    return ser_line.size() > 4 ? std::string_view{ser_line}.substr(4) : std::string_view{};
}

int NntpSession::command(std::string_view bp)
{
    const std::string command{bp};
    std::time_t       now;
#if defined(DEBUG) && defined(FLUSH)
    if (g_debug & DEB_NNTP)
    {
        fmt::print(">{}\n", command);
    }
#endif
    last_command = command;
    if (!link.connection)
    {
        return nntp_handle_timeout();
    }
    const std::string_view verb = bp.substr(0, bp.find(' '));
    if (((link.require_tls_for_auth && string_case_equal(verb, "AUTHINFO")) ||
         (link.require_tls_for_posting && string_case_equal(verb, "POST"))) &&
        nntp_require_tls() < 0)
    {
        return -2;
    }
    last_command = command;
    const bool setup_command = command == "CAPABILITIES" || command == "MODE READER" || command == "STARTTLS";
    if ((link.flags & NNTP_FORCE_AUTH_NOW) && !setup_command)
    {
        link.flags &= ~NNTP_FORCE_AUTH_NOW;
        return nntp_handle_auth_err();
    }
    if (!(link.flags & NNTP_NEW_CMD_OK))
    {
        int ret = nntp_handle_nested_lists();
        if (ret <= 0)
        {
            return ret;
        }
    }
    error_code_t ec;
    link.connection->write_line(command, ec);
    if (ec)
    {
        return nntp_handle_timeout();
    }
    now = std::time((std::time_t *) nullptr);
    last_command_diff = now - link.last_command;
    link.last_command = now;
    return 1;
}

int NntpSession::unsupported_command(std::string_view command)
{
    ser_line = fmt::format("500 {} is unavailable.", command);
    return -1;
}

void NntpSession::remember_selection()
{
    const std::string_view command{last_command};
    const int              code = nntp_response_code(ser_line);
    std::istringstream     response{ser_line};
    int                    status{};
    if (code == 211 && string_case_equal(command.substr(0, command.find(' ')), "GROUP"))
    {
        long        count{}, first{}, last{};
        std::string group;
        if (response >> status >> count >> first >> last >> group)
        {
            link.selected_group = std::move(group);
            link.selected_article = count > 0 ? first : 0;
        }
    }
    else if (code >= 220 && code <= 223 && command.find('<') == std::string_view::npos)
    {
        long article{};
        if (response >> status >> article)
        {
            link.selected_article = article;
        }
    }
}

int NntpSession::check()
{
    bool retried_timeout{};
    bool retried_tls{};

read_it:
    SigIntHolder holder;
    errno = 0;
    error_code_t ec;
    ser_line = link.connection->read_line(ec);
    const int read_errno = errno;
    int       ret = ec ? -2 : 0;
    holder.release();
    if (ret < 0)
    {
        if (read_errno == EINTR)
        {
            goto read_it;
        }
        ser_line = "503 Server closed connection.";
    }
    if (!retried_timeout && nntp_response_code(ser_line) == NNTP_TMPERR_VAL //
        && allow_timeout && last_command_diff > 60)
    {
        ret = nntp_handle_timeout();
        switch (ret)
        {
        case 1:
            retried_timeout = true;
            goto read_it;

        case 0: // We're quitting, so pretend it's OK
            ser_line = "205 Ok";
            break;

        default:
            break;
        }
    }
    else if (!ser_line.empty() && ser_line.front() <= NNTP_CLASS_CONT && ser_line.front() >= NNTP_CLASS_INF)
    {
        ret = 1; // (this includes NNTP_CLASS_OK)
    }
    else if (ret >= 0 && !ser_line.empty() && ser_line.front() == NNTP_CLASS_FATAL)
    {
        ret = -1;
    }
    // Even though the following check doesn't catch all possible lists, the
    // bit will get set right when the caller checks NntpSession::at_list_end().
    if (nntp_response_code(ser_line) == NNTP_LIST_FOLLOWS_VAL || nntp_response_code(ser_line) == NNTP_CAPABILITIES_VAL)
    {
        link.flags &= ~NNTP_NEW_CMD_OK;
    }
    else
    {
        link.flags |= NNTP_NEW_CMD_OK;
    }
    const std::size_t len = ser_line.size();
    if (len >= 2 && ser_line[len - 1] == '\n' && ser_line[len - 2] == '\r')
    {
        ser_line.erase(len - 2);
    }
#if defined(DEBUG) && defined(FLUSH)
    if (g_debug & DEB_NNTP)
    {
        fmt::print("<{}\n", ser_line);
    }
#endif
    if (!retried_tls && nntp_response_code(ser_line) == NNTP_ENCRYPTION_REQUIRED_VAL &&
        link.auth_state != NntpAuthState::AUTHENTICATING && link.security == NntpSecurity::CLEAR_TEXT &&
        link.allow_starttls && !link.tls_attempted)
    {
        const std::string command = last_command;
        if (nntp_start_tls() < 0 || this->command(command) <= 0)
        {
            return -2;
        }
        retried_tls = true;
        goto read_it;
    }
    if (nntp_response_code(ser_line) == NNTP_AUTH_NEEDED_VAL && last_command != "STARTTLS" &&
        link.auth_state == NntpAuthState::UNAUTHENTICATED &&
        !string_case_equal(std::string_view{last_command}.substr(0, last_command.find(' ')), "AUTHINFO"))
    {
        const bool reader_mode = last_command == "MODE READER";
        ret = nntp_handle_auth_err();
        if (ret > 0 && !reader_mode)
        {
            goto read_it;
        }
    }
    if (ret > 0)
    {
        remember_selection();
    }
    return ret;
}

// This returns 1 when it reads a full line, 0 if it reads a partial
// line, and -2 on EOF/error. A full line may contain len bytes.
// Partial fragments contain len - 1 bytes. The limit must exceed one.
//
NNTPGetsResult NntpSession::gets(std::string &line, int len)
{
    SigIntHolder holder;

    error_code_t ec;
    if (gets_line.empty())
    {
        gets_line = link.connection->read_line(ec);
        if (ec)
        {
            return NGSR_ERROR;
        }
        if (const std::size_t line_len = gets_line.size();
            line_len >= 2 && gets_line[line_len - 2] == '\r' && gets_line[line_len - 1] == '\n')
        {
            gets_line.erase(line_len - 2);
        }
    }

    if (len >= static_cast<int>(gets_line.length()))
    {
        line = gets_line;
        gets_line.clear();
        return NGSR_FULL_LINE;
    }

    const std::size_t fragment_size = static_cast<std::size_t>(len - 1);
    line.assign(gets_line, 0, fragment_size);
    gets_line.erase(0, fragment_size);
    return NGSR_PARTIAL_LINE;
}

NntpListRowStatus NntpSession::read_list_row(std::string &row)
{
    if (!link.connection)
    {
        return NntpListRowStatus::TRANSPORT_FAILURE;
    }
    error_code_t error;
    {
        const SigIntHolder holder;
        row = read_line(error);
    }
    if (error)
    {
        gets_clear_buffer();
        link.flags |= NNTP_NEW_CMD_OK;
        return NntpListRowStatus::TRANSPORT_FAILURE;
    }
    if (row.size() >= 2 && row.compare(row.size() - 2, 2, "\r\n") == 0)
    {
        row.resize(row.size() - 2);
    }
    return at_list_end(row) ? NntpListRowStatus::TERMINATOR : NntpListRowStatus::RECORD;
}

void NntpSession::gets_clear_buffer()
{
    gets_line.clear();
}

void NntpSession::close(bool send_quit)
{
    if (send_quit && link.connection)
    {
        if (command("QUIT") > 0)
        {
            check();
        }
    }
    link.connection.reset();
    link.capabilities = {};
    link.unsupported_commands.clear();
    link.flags |= NNTP_NEW_CMD_OK;
    link.security = NntpSecurity::CLEAR_TEXT;
    link.auth_state = NntpAuthState::UNAUTHENTICATED;
    link.tls_attempted = false;
    link.selected_group.clear();
    link.selected_article = 0;
}
