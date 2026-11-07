/* NNTPLink.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <nntp/NNTPLink.h>

bool NNTPLink::at_list_end(std::string_view s)
{
    if (!s.empty() && s[0] == '.' && (s.size() == 1 || s[1] == '\r'))
    {
        flags |= NNTP_NEW_CMD_OK;
        return true;
    }
    flags &= ~NNTP_NEW_CMD_OK;
    return false;
}

NNTPLink::AuthMethod NNTPLink::authentication_method()
{
    if (capabilities.has("AUTHINFO", "USER"))
    {
        return AuthMethod::USER_PASS;
    }
    if (capabilities.has("AUTHINFO", "SASL"))
    {
        return AuthMethod::SASL;
    }
    return !capabilities.has("AUTHINFO") && allow_legacy_auth ? AuthMethod::USER_PASS : AuthMethod::UNAVAILABLE;
}
