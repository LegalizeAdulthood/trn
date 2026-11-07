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
