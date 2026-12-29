/* nntp/NNTPLink.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_NNTP_LINK_H
#define TRN_NNTP_LINK_H

#include <nntp/INNTPConnection.h>
#include <nntp/NntpCapabilities.h>
#include <trn/enum-flags.h>

#include <ctime>
#include <string>
#include <string_view>
#include <vector>

enum NNTPFlags
{
    NNTP_NONE = 0x0000,
    NNTP_NEW_CMD_OK = 0x0001,
    NNTP_FORCE_AUTH_NEEDED = 0x0002,
    NNTP_FORCE_AUTH_NOW = 0x0004
};
DECLARE_FLAGS_ENUM(NNTPFlags, int);

enum class NntpSecurity
{
    CLEAR_TEXT,
    START_TLS,
    IMPLICIT_TLS
};

enum class NntpAuthState
{
    UNAUTHENTICATED,
    AUTHENTICATING,
    AUTHENTICATED
};

struct NNTPLink
{
    bool at_list_end(std::string_view s);

    // TODO: private
    enum class AuthMethod
    {
        UNAVAILABLE,
        USER_PASS,
        SASL
    };

    AuthMethod authentication_method();

    ConnectionPtr    connection;
    std::time_t      last_command;
    int              port_number;
    NNTPFlags        flags;
    bool             trailing_cr;
    NntpCapabilities capabilities;
    // Sorted command names rejected by this session.
    std::vector<std::string> unsupported_commands;
    NntpSecurity             security{NntpSecurity::CLEAR_TEXT};
    NntpAuthState            auth_state{NntpAuthState::UNAUTHENTICATED};
    bool                     allow_legacy_auth{true};
    bool                     allow_starttls{true};
    bool                     implicit_tls{};
    bool                     require_tls_for_auth{};
    bool                     require_tls_for_posting{};
    bool                     tls_attempted{};
    std::string              selected_group;
    long                     selected_article{};
};

#endif
