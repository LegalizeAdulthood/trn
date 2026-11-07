/* trn/NewsgroupData.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_NEWSGROUP_DATA_H
#define TRN_NEWSGROUP_DATA_H

#include <config/typedef.h>
#include <trn/enum-flags.h>

#include <cstdint>
#include <string>
#include <string_view>

struct DataSource;
struct Newsrc;

enum NewsgroupFlags : std::uint8_t
{
    NF_NONE = 0x00,
    NF_SEL = 0x01,
    NF_DEL = 0x02,
    NF_DEL_SEL = 0x04,
    NF_INCLUDED = 0x10,
    NF_UNTHREADED = 0x40,
    NF_VISIT = 0x80
};
DECLARE_FLAGS_ENUM(NewsgroupFlags, std::uint8_t);

struct NewsgroupData
{
    ArticleNum       get_newsgroup_size();
    bool             newsgroup_wanted();
    void             catch_up(int leave_count, int output_level);
    void             set_to_read(bool lax_high_check);
    bool             has_full_active_list() const;
    bool             uses_source(const DataSource *source) const;
    bool             same_source(const NewsgroupData &other) const;
    void             check_expired(ArticleNum first);
    void             abandon_newsgroup();
    bool             relocate_newsgroup(NewsgroupNum newnum);
    std::string_view rc_line() const;
    std::string_view rc_numbers() const;
    std::string_view rc_name() const;
    void             hide_subscribe_char();
    void             show_subscribe_char();
    void             mark_changed();
    void             subscribe();
    void             unsubscribe();
    void             set_rc_line(std::string line, ArticleUnread unread);

    NewsgroupData *m_prev;
    NewsgroupData *m_next;
    Newsrc        *m_rc;             // which rc is this line from?
    std::string    m_rc_line;        // group's .newsrc line
    ArticleNum     m_abs_first;      // 1st real article in newsgroup
    ArticleNum     m_ng_max;         // high message num for the group
    ArticleUnread  m_to_read;        // number of articles to be read in newsgroup
                                     // < 0 is invalid or unsubscribed newsgroup
    NewsgroupNum   m_num;            // a possible sort order for this group
    int            m_num_offset;     // offset from rcline to numbers on line
    char           m_subscribe_char; // holds the character : or ! while spot is \0
    NewsgroupFlags m_flags;          // flags for each group
};

#endif
