/* trn/HeaderTypes.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_HEADER_TYPES_H
#define TRN_HEADER_TYPES_H

#include <config/typedef.h>
#include <trn/enum-flags.h>

#include <cstdint>
#include <string>

// types of header lines
// (These must stay in alphabetic order at least in the first letter.
// Within each letter it helps to arrange in increasing likelihood.)
//
enum HeaderLineType
{
    PAST_HEADER = 0,        // body
    SHOWN_LINE,             // unrecognized but shown
    HIDDEN_LINE,            // unrecognized but hidden
    CUSTOM_LINE,            // to isolate a custom line
    SOME_LINE,              // default for unrecognized
    HEAD_FIRST = SOME_LINE, // first header line
    AUTHOR_LINE,            // Author
    BYTES_LINE,             // Bytes
    CONT_NAME_LINE,         // Content-Name
    CONT_DISP_LINE,         // Content-Disposition
    CONT_LEN_LINE,          // Content-Length
    CONT_XFER_LINE,         // Content-Transfer-Encoding
    CONT_TYPE_LINE,         // Content-Type
    DIST_LINE,              // distribution
    DATE_LINE,              // date
    EXPIR_LINE,             // expires
    FOLLOW_LINE,            // followup-to
    FROM_LINE,              // from
    IN_REPLY_LINE,          // in-reply-to
    KEYW_LINE,              // keywords
    LINES_LINE,             // lines
    MIME_VER_LINE,          // mime-version
    MSG_ID_LINE,            // message-id
    NEWSGROUPS_LINE,        // newsgroups
    PATH_LINE,              // path
    RVER_LINE,              // relay-version
    REPLY_LINE,             // reply-to
    REFS_LINE,              // references
    SUMMARY_LINE,           // summary
    SUBJ_LINE,              // subject
    XREF_LINE,              // xref
    HEAD_LAST,              // total # of headers
};

enum HeaderTypeFlags : std::uint8_t
{
    HT_NONE = 0x0,
    HT_HIDE = 0x01,      // hide this line
    HT_MAGIC = 0x02,     // do any special processing on this line
    HT_CACHED = 0x04,    // this information is cached article data
    HT_DEF_HIDE = 0x08,  // hidden by default
    HT_DEF_MAGIC = 0x10, // magic by default
    HT_MAGIC_OK = 0x20,  // magic even possible for line
};
DECLARE_FLAGS_ENUM(HeaderTypeFlags, std::uint8_t);

struct HeaderType
{
    std::string     name;   // header line identifier
    char            length; // the header's string length
    HeaderTypeFlags flags;  // the header's flags
};

struct HeaderPosition
{
    ArticlePosition min_pos{}; // pointer to beginning of line in article
    ArticlePosition max_pos{}; // pointer to end of line in article
};

struct UserHeaderType
{
    std::string name;   // user-defined headers
    char        length; // the header's string length
    char        flags;  // the header's flags
};

#endif
