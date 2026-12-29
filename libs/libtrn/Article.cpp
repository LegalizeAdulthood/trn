// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/Article.h>

#include "bits-internal.h"
#include "thread-letters.h"

#include <config/common.h>
#include <trn/bits.h>
#include <trn/cache.h>
#include <trn/head.h>
#include <trn/intrp.h>
#include <trn/ng.h>
#include <trn/rt-process.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/rthread.h>
#include <trn/string-algos.h>
#include <trn/Subject.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>

#include <fmt/format.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <string_view>

static Subject *s_fake_had_subj{}; // the fake-turned-real article had this subject

static bool is_message_id_close_substitute(char ch)
{
    switch (ch)
    {
    case '<':
    case '-':
    case '!':
    case '%':
    case ')':
    case '|':
    case ':':
    case '}':
    case '*':
    case '+':
    case '#':
    case ']':
    case '@':
    case '$':
        return true;
    }
    return false;
}

// Check if the string we've found looks like a valid message-id reference.
static std::string_view valid_message_id(std::string_view reference)
{
    if (reference.size() < 2)
    {
        return {};
    }
    if (reference.back() == '>' && reference[reference.size() - 2] == '>')
    {
        reference.remove_suffix(1);
    }
    // Id must be "<...@...>"
    const bool has_close = reference.back() == '>';
    if (reference.front() != '<' || (!has_close && !is_message_id_close_substitute(reference.back())))
    {
        return {};
    }
    const std::size_t mid = reference.find('@');
    if (mid == std::string_view::npos || mid == 1 || mid + 1 == reference.size() - 1)
    {
        return {};
    }
    return reference;
}

// The article has all it's data in place, so add it to the list of articles
// with the same subject.
//
void Article::cache_article()
{
    Article* next;
    Article* ap2;

    if (!(next = m_subj->m_articles) || m_date < next->m_date)
    {
        m_subj->m_articles = this;
    }
    else
    {
        while ((next = (ap2 = next)->m_subj_next) && next->m_date <= m_date)
        {
        }
        ap2->m_subj_next = this;
    }
    m_subj_next = next;
    m_flags |= AF_CACHED;

    if (!!(m_flags & AF_UNREAD) ^ g_sel.rereading)
    {
        if (m_subj->m_flags & g_sel.mask)
        {
            select_article(AUTO_KILL_NONE);
        }
        else
        {
            if (m_subj->m_flags & SF_WAS_SELECTED)
            {
                select_article(AUTO_KILL_NONE);
            }
            m_subj->m_flags |= SF_VISIT;
        }
    }

    if (g_join_subject_len != 0)
    {
        check_for_near_subj();
    }
}

void Article::check_poster()
{
    if (g_auto_select_postings && (m_flags & AF_EXISTS) && m_from)
    {
        {
            std::string_view from_text{*m_from};
            if (const std::size_t open = from_text.find('<'); open != std::string_view::npos) // grab the good part
            {
                from_text.remove_prefix(open + 1);
                if (const std::size_t close = from_text.find('>'); close != std::string_view::npos)
                {
                    from_text = from_text.substr(0, close);
                }
            }
            else if (const std::size_t comment = from_text.find('('); comment != std::string_view::npos)
            {
                from_text = from_text.substr(0, comment);
                while (!from_text.empty() && from_text.back() == ' ')
                {
                    from_text.remove_suffix(1);
                }
            }

            std::string_view user = from_text;
            std::string_view host = from_text;
            if (const std::size_t percent = from_text.find('%'); percent != std::string_view::npos)
            {
                user = from_text.substr(0, percent);
                host = from_text.substr(percent + 1);
            }
            else if (const std::size_t at = from_text.find('@'); at != std::string_view::npos)
            {
                user = from_text.substr(0, at);
                host = from_text.substr(at + 1);
            }
            else if (const std::size_t bang = from_text.rfind('!'); bang != std::string_view::npos)
            {
                host = from_text.substr(0, bang);
                user = from_text.substr(bang + 1);
            }

            if (user == std::string_view{g_login_name})
            {
                if (in_string(host, g_host_name, false))
                {
                    switch (g_auto_select_postings)
                    {
                    case '.':
                        select_sub_thread(this,AUTO_SEL_FOL);
                        break;

                    case '+':
                        select_articles_thread(AUTO_SEL_THD);
                        break;

                    case 'p':
                        if (m_parent)
                        {
                            select_sub_thread(m_parent,AUTO_SEL_FOL);
                        }
                        else
                        {
                            select_sub_thread(this,AUTO_SEL_FOL);
                        }
                        break;
                    }
                }
                else
                {
#ifdef REPLYTO_POSTER_CHECKING
                    std::string reply_buf = fetch_lines(article_num(), REPLY_LINE);
                    if (in_string(reply_buf, g_login_name, true))
                    {
                        select_sub_thread(this, AUTO_SEL_FOL);
                    }
#endif
                }
            }
        }
    }
}

// Return a view of a cached header line for the indicated article.
// Truncated headers (e.g. from a .thread file) are optionally ignored.
//
std::string_view Article::get_cached_line_view(HeaderLineType which_line, bool no_truncs) const
{
    switch (which_line)
    {
    case SUBJ_LINE:
        if (!m_subj || (no_truncs && (m_subj->m_flags & SF_SUBJ_TRUNCATED)))
        {
            return {};
        }
        return (m_flags & AF_HAS_RE) ? m_subj->text() : m_subj->stripped_view();

    case FROM_LINE:
        return m_from ? std::string_view{*m_from} : std::string_view{};

    case XREF_LINE:
        return m_xrefs ? std::string_view{*m_xrefs} : std::string_view{};

    case MSG_ID_LINE:
        return m_msg_id ? std::string_view{*m_msg_id} : std::string_view{};

    default:
        return {};
    }
}

std::string Article::get_cached_line_text(HeaderLineType which_line, bool no_truncs) const
{
    switch (which_line)
    {
    case LINES_LINE:
        return std::to_string(m_lines);

    case BYTES_LINE:
        return std::to_string(m_bytes);

    default:
        return std::string{get_cached_line_view(which_line, no_truncs)};
    }
}

void Article::clear_article()
{
    m_from.reset();
    m_msg_id.reset();
    m_xrefs.reset();
}

// mark an article unread, keeping track of to_read[]
//
void Article::one_more()
{
    if (!(m_flags & AF_UNREAD))
    {
        ArticleNum art_num = m_num;
        check_first(art_num);
        m_flags |= AF_UNREAD;
        m_flags &= ~AF_DEL;
        g_newsgroup_ptr->m_to_read++;
        if (m_subj)
        {
            if (g_sel.selected_only)
            {
                if ((m_subj->m_flags & static_cast<SubjectFlags>(g_sel.mask)) &&
                    !(m_flags & static_cast<ArticleFlags>(g_sel.mask)))
                {
                    m_flags |= static_cast<ArticleFlags>(g_sel.mask);
                    g_selected_count++;
                }
            }
            else
            {
                m_subj->m_flags |= SF_VISIT;
            }
        }
    }
}

// mark an article read, keeping track of to_read[]
//
void Article::one_less()
{
    if (m_flags & AF_UNREAD)
    {
        m_flags &= ~AF_UNREAD;
        // Keep g_selected_count accurate
        if (m_flags & static_cast<ArticleFlags>(g_sel.mask))
        {
            g_selected_count--;
            m_flags &= ~static_cast<ArticleFlags>(g_sel.mask);
        }
        if (g_newsgroup_ptr->m_to_read > TR_NONE)
        {
            g_newsgroup_ptr->m_to_read--;
        }
    }
}

void Article::one_missing()
{
    g_missing_count += (m_flags & AF_UNREAD) != 0;
    one_less();
    m_flags = (m_flags & ~(AF_HAS_RE|AF_YANK_BACK|AF_EXISTS))
              | AF_CACHED|AF_THREADED;
}

// mark an article as unread, with possible xref chasing
//
void Article::unmark_as_read()
{
    one_more();
#ifdef MARK_XREFS_UNREAD
    if (has_xrefs() && !(m_flags & AF_M_CHASE))
    {
        m_flags |= AF_M_CHASE;
        note_chase_xref();
    }
#endif
}

// temporarily mark article as read.  When newsgroup is exited, articles
// will be marked as unread.  Called via M command
//
void Article::delay_unmark()
{
    if (!(m_flags & AF_YANK_BACK))
    {
        m_flags |= AF_YANK_BACK;
        g_dm_count++;
    }
}

// Bump the param to the next article in depth-first order.
//
Article *Article::bump_article()
{
    int depth = 0;
    return bump_article(depth);
}

// Track depth while optionally skipping this article's descendants.
Article *Article::bump_article(int &depth, bool descend)
{
    if (descend && m_child1)
    {
        ++depth;
        return m_child1;
    }
    Article *ap{this};
    while (!ap->m_sibling)
    {
        ap = ap->m_parent;
        --depth;
        if (!ap)
        {
            return nullptr;
        }
    }
    return ap->m_sibling;
}

// Find the next article on a level relative to this article's depth.
// Level zero skips descendants and continues along the current level.
Article *Article::next_on_level(int level)
{
    int      depth = 0;
    Article *ap = this;
    do
    {
        ap = ap->bump_article(depth, depth < level);
    } while (ap && depth != level);
    return ap;
}

Article *Article::last_on_level(int level, const Article *before)
{
    Article *last = nullptr;
    for (Article *ap = level ? next_on_level(level) : this; ap && ap != before; ap = ap->next_on_level())
    {
        last = ap;
    }
    return last;
}

// Bump the param to the next REAL article.  Uses subject order in a
// non-threaded group; honors the g_breadth_first flag in a threaded one.
//
Article *Article::next_article()
{
    Article *ap{this};
try_again:
    if (!g_threaded_group)
    {
        ap = ap->m_subj_next;
        goto done;
    }
    if (g_breadth_first)
    {
        Article *next = ap->next_on_level();
        if (!next)
        {
            int next_depth = 1;
            for (Article *parent = ap->m_parent; parent; parent = parent->m_parent)
            {
                ++next_depth;
            }
            next = ap->m_subj->m_thread->next_on_level(next_depth);
        }
        ap = next;
        goto done;
    }
    ap = ap->bump_article();
done:
    if (ap && !(ap->m_flags & AF_EXISTS))
    {
        ap->one_less();
        goto try_again;
    }
    return ap;
}

// Bump the param to the previous REAL article.  Uses subject order in a
// non-threaded group.
//
Article *Article::prev_article()
{
    Article *ap{this};
try_again:
    Article *initial_ap = ap;
    if (!g_threaded_group)
    {
        ap = ap->m_subj->m_articles;
        if (ap == initial_ap)
        {
            ap = nullptr;
        }
        else
        {
            while (ap->m_subj_next != initial_ap)
            {
                ap = ap->m_subj_next;
            }
        }
        goto done;
    }
    if (g_breadth_first)
    {
        int target_depth = 0;
        for (Article *parent = ap->m_parent; parent; parent = parent->m_parent)
        {
            ++target_depth;
        }
        Article *root = ap->m_subj->m_thread;
        Article *previous = root->last_on_level(target_depth, ap);
        if (!previous && target_depth)
        {
            previous = root->last_on_level(target_depth - 1);
        }
        ap = previous;
        goto done;
    }
    ap = (ap->m_parent ? ap->m_parent->m_child1 : ap->m_subj->m_thread);
    if (ap == initial_ap)
    {
        ap = ap->m_parent;
        goto done;
    }
    while (ap->m_sibling != initial_ap)
    {
        ap = ap->m_sibling;
    }
    while (ap->m_child1)
    {
        ap = ap->m_child1;
        while (ap->m_sibling)
        {
            ap = ap->m_sibling;
        }
    }
done:
    if (ap && !(ap->m_flags & AF_EXISTS))
    {
        ap->one_less();
        goto try_again;
    }
    return ap;
}

// Select a single article.
//
void Article::select_article(AutoKillFlags auto_flags)
{
    const ArticleFlags desired_flags = (g_sel.rereading ? AF_EXISTS : (AF_EXISTS | AF_UNREAD));
    bool echo = (auto_flags & ALSO_ECHO) != 0;
    auto_flags &= AUTO_SEL_MASK;
    if ((m_flags & (AF_EXISTS | AF_UNREAD)) == desired_flags)
    {
        if (!(m_flags & static_cast<ArticleFlags>(g_sel.mask)))
        {
            g_selected_count++;
            if (g_verbose && echo && g_general_mode != GM_SELECTOR)
            {
                fmt::print("\tSelected");
            }
        }
        m_flags = (m_flags & ~AF_DEL) | static_cast<ArticleFlags>(g_sel.mask);
    }
    if (auto_flags)
    {
        change_auto_flags(auto_flags);
    }
    if (m_subj)
    {
        if (!(m_subj->m_flags & g_sel.mask))
        {
            g_selected_subj_cnt++;
        }
        m_subj->m_flags = (m_subj->m_flags & ~SF_DEL) | static_cast<SubjectFlags>(g_sel.mask) | SF_VISIT;
    }
    g_sel.selected_only = (g_sel.selected_only || g_selected_count != 0);
}

// Select this article's subject.
//
void Article::select_articles_subject(AutoKillFlags auto_flags)
{
    if (m_subj && m_subj->m_articles)
    {
        m_subj->select_subject(auto_flags);
    }
    else
    {
        select_article(auto_flags);
    }
}

// Select this article's thread.
//
void Article::select_articles_thread(AutoKillFlags auto_flags)
{
    if (m_subj && m_subj->has_thread())
    {
        m_subj->select_thread(auto_flags);
    }
    else
    {
        select_articles_subject(auto_flags);
    }
}

// Select all the articles in a thread.
//
void Article::select_thread(AutoKillFlags auto_flags)
{
    Subject *sp = m_subj;
    do
    {
        sp->select_subject(auto_flags);
        sp = sp->m_thread_link;
    } while (sp != m_subj);
}

// Deselect a single article.
//
void Article::deselect_article(AutoKillFlags auto_flags)
{
    const bool echo = (auto_flags & ALSO_ECHO) != 0;
    auto_flags &= AUTO_SEL_MASK;
    if (m_flags & static_cast<ArticleFlags>(g_sel.mask))
    {
        m_flags &= ~static_cast<ArticleFlags>(g_sel.mask);
        if (!g_selected_count--)
        {
            g_selected_count = 0;
        }
        if (g_verbose && echo && g_general_mode != GM_SELECTOR)
        {
            fmt::print("\tDeselected");
        }
    }
    if (g_sel.rereading && g_sel.mode == SM_ARTICLE)
    {
        m_flags |= AF_DEL;
    }
}

// Deselect this article's subject.
//
void Article::deselect_articles_subject()
{
    if (m_subj && m_subj->m_articles )
    {
        m_subj->deselect_subject();
    }
    else
    {
        deselect_article(AUTO_KILL_NONE);
    }
}

// Deselect this article's thread.
//
void Article::deselect_articles_thread()
{
    if (m_subj && m_subj->has_thread())
    {
        m_subj->deselect_thread();
    }
    else
    {
        deselect_articles_subject();
    }
}

// Deselect all the articles in a thread.
//
void Article::deselect_thread()
{
    Subject *sp = m_subj;
    do
    {
        sp->deselect_subject();
        sp = sp->m_thread_link;
    } while (sp != m_subj);
}

// Kill all unread articles attached to this article's subject.
//
void Article::kill_articles_subject(AutoKillFlags auto_flags)
{
    if (m_subj && m_subj->m_articles)
    {
        m_subj->kill_subject(auto_flags);
    }
    else
    {
        if (auto_flags & SET_TO_RETURN)
        {
            delay_unmark();
        }
        set_read();
        auto_flags &= AUTO_KILL_MASK;
        if (auto_flags)
        {
            change_auto_flags(auto_flags);
        }
    }
}

// Kill all unread articles attached to this article's thread.
//
void Article::kill_articles_thread(AutoKillFlags auto_flags)
{
    if (m_subj && m_subj->has_thread())
    {
        m_subj->kill_thread(auto_flags);
    }
    else
    {
        kill_articles_subject(auto_flags);
    }
}

// Kill all unread articles attached to the given thread.
//
void Article::kill_thread(AutoKillFlags auto_flags)
{
    Subject *sp = m_subj;
    do
    {
        sp->kill_subject(auto_flags);
        sp = sp->m_thread_link;
    } while (sp != m_subj);
}

// Unkill all the articles attached to the given thread.
//
void Article::unkill_thread()
{
    Subject *sp = m_subj;
    do
    {
        sp->unkill_subject();
        sp = sp->m_thread_link;
    } while (sp != m_subj);
}

// Clear the auto flags in all unread articles attached to the given thread.
//
void Article::clear_thread()
{
    Subject *sp = m_subj;
    do
    {
        sp->clear_subject();
        sp = sp->m_thread_link;
    } while (sp != m_subj);
}

Subject *Article::thread_subject() const
{
    return m_subj->thread_subject();
}

void Article::change_auto_flags(AutoKillFlags auto_flag)
{
    if (auto_flag > (m_auto_flags & (AUTO_KILL_MASK | AUTO_SEL_MASK)))
    {
        if (m_auto_flags & AUTO_OLD)
        {
            g_kill_store.change_thread_cnt++;
        }
        m_auto_flags = auto_flag;
        g_kill_store.state |= g_kill_store.thread_change_set;
    }
}

void Article::clear_auto_flags()
{
    if (m_auto_flags)
    {
        if (m_auto_flags & AUTO_OLD)
        {
            g_kill_store.change_thread_cnt++;
        }
        m_auto_flags = AUTO_KILL_NONE;
        g_kill_store.state |= g_kill_store.thread_change_set;
    }
}

void Article::perform_auto_flags(AutoKillFlags thread_flags, AutoKillFlags subj_flags, AutoKillFlags chain_flags)
{
    if (thread_flags & AUTO_SEL_THD)
    {
        if (g_sel.mode == SM_THREAD)
        {
            select_articles_thread(AUTO_SEL_THD);
        }
        else
        {
            select_articles_subject(AUTO_SEL_THD);
        }
    }
    else if (subj_flags & AUTO_SEL_SBJ)
    {
        select_articles_subject(AUTO_SEL_SBJ);
    }
    else if (chain_flags & AUTO_SEL_FOL)
    {
        select_sub_thread(this, AUTO_SEL_FOL);
    }
    else if (m_auto_flags & AUTO_SEL_1)
    {
        select_article(AUTO_SEL_1);
    }

    if (thread_flags & AUTO_KILL_THD)
    {
        if (g_sel.mode == SM_THREAD)
        {
            kill_articles_thread(AFFECT_ALL | AUTO_KILL_THD);
        }
        else
        {
            kill_articles_subject(AFFECT_ALL | AUTO_KILL_THD);
        }
    }
    else if (subj_flags & AUTO_KILL_SBJ)
    {
        kill_articles_subject(AFFECT_ALL | AUTO_KILL_SBJ);
    }
    else if (chain_flags & AUTO_KILL_FOL)
    {
        kill_sub_thread(this, AFFECT_ALL | AUTO_KILL_FOL);
    }
    else if (m_auto_flags & AUTO_KILL_1)
    {
        mark_as_read();
    }
}

bool Article::valid_article()
{
    if (m_msg_id)
    {
        *m_msg_id = fix_msg_id(*m_msg_id);
        HashDatum data = g_hash_cursor.fetch(g_msg_id_hash, *m_msg_id);
        if (data.dat_len)
        {
            const unsigned hash_flags = data.dat_len;
            free_pending_msg_id(&data);
            m_auto_flags = static_cast<AutoKillFlags>(hash_flags) & (AUTO_SEL_MASK | AUTO_KILL_MASK);
            if ((hash_flags & KF_AGE_MASK) == 0)
            {
                m_auto_flags |= AUTO_OLD;
            }
            else
            {
                g_kill_store.change_thread_cnt++;
            }
            data.dat_len = 0;
        }
        Article *fake_ap = (Article*)data.dat_ptr;
        if (fake_ap == nullptr)
        {
            data.dat_ptr = (char*)this;
            g_hash_cursor.store_last(data);
            s_fake_had_subj = nullptr;
            return true;
        }
        if (fake_ap == this)
        {
            s_fake_had_subj = nullptr;
            return true;
        }

        // Whenever we replace a fake art with a real one, it's a lot of work
        // cleaning up the references.  Fortunately, this is not often.
        if (fake_ap && (fake_ap->m_flags & AF_TMP_MEM))
        {
            m_parent = fake_ap->m_parent;
            m_child1 = fake_ap->m_child1;
            m_sibling = fake_ap->m_sibling;
            s_fake_had_subj = fake_ap->m_subj;
            if (fake_ap->m_auto_flags)
            {
                m_auto_flags |= fake_ap->m_auto_flags;
                g_kill_store.state |= g_kill_store.thread_change_set;
            }
            if (g_nav.current.art == fake_ap)
            {
                g_nav.current = {m_num, this};
            }
            if (g_nav.recent.art == fake_ap)
            {
                g_nav.recent = {m_num, this};
            }
            Article *ap = m_parent;
            if (ap != nullptr)
            {
                if (ap->m_child1 == fake_ap)
                {
                    ap->m_child1 = this;
                }
                else
                {
                    ap = ap->m_child1;
                    // This sibling-search code is duplicated below
                    while (ap->m_sibling)
                    {
                        if (ap->m_sibling == fake_ap)
                        {
                            ap->m_sibling = this;
                            break;
                        }
                        ap = ap->m_sibling;
                    }
                    // End of sibling-search code
                }
            }
            else if (s_fake_had_subj)
            {
                Subject* sp = s_fake_had_subj;
                ap = sp->m_thread;
                if (ap == fake_ap)
                {
                    do
                    {
                        sp->m_thread = this;
                        sp = sp->m_thread_link;
                    } while (sp != s_fake_had_subj);
                }
                else
                {
                    // This sibling-search code is duplicated above
                    while (ap->m_sibling)
                    {
                        if (ap->m_sibling == fake_ap)
                        {
                            ap->m_sibling = this;
                            break;
                        }
                        ap = ap->m_sibling;
                    }
                    // End of sibling-search code
                }
            }
            for (ap = m_child1; ap; ap = ap->m_sibling)
            {
                ap->m_parent = this;
            }
            fake_ap->clear_article();
            delete fake_ap;
            data.dat_ptr = (char*)this;
            g_hash_cursor.store_last(data);
            return true;
        }
    }
    // Forget about the duplicate message-id or bogus article.
    uncache_article(true);
    return false;
}

// Take all the data we've accumulated about the article and shove it into
// the article tree at the best place we can deduce.
//
void Article::thread_article(std::string_view references)
{
    Article* ap;
    Article* prev;
    AutoKillFlags chain_autofl =
        m_auto_flags | (m_subj->m_articles ? m_subj->m_articles->m_auto_flags : AUTO_KILL_NONE);
    AutoKillFlags subj_autofl = AUTO_KILL_NONE;
    const bool rethreading = (m_flags & AF_THREADED) != 0;

    // We're definitely not a fake anymore
    m_flags = (m_flags & ~AF_FAKE) | AF_THREADED;

    // If the article was already part of an existing thread, unlink it
    // to try to put it in the best possible spot.
    if (s_fake_had_subj)
    {
        if (s_fake_had_subj->m_thread != m_subj->m_thread)
        {
            merge_threads(s_fake_had_subj, m_subj);
        }
        // Check for a real or shared-fake parent
        ap = m_parent;
        while (ap && (ap->m_flags & AF_FAKE) && !ap->m_child1->m_sibling)
        {
            prev = ap;
            ap = ap->m_parent;
        }
        Article *stopper = ap;
        unlink_child(this);
        // We'll assume that this article has as good or better references
        // than the child that faked us initially.  Free the fake reference-
        // chain and process our references as usual.
        for (ap = m_parent; ap != stopper; ap = prev)
        {
            unlink_child(ap);
            prev = ap->m_parent;
            ap->m_date = 0;
            ap->m_subj = nullptr;
            ap->m_parent = nullptr;
            // don't free it until group exit since we probably re-use it
        }
        m_parent = nullptr;              // neaten up
        m_sibling = nullptr;
    }

    // If we have references, process them from the right end one at a time
    // until we either run into somebody, or we run out of references.
    if (!references.empty())
    {
        prev = this;
        ap = nullptr;
        std::size_t cp = references.rfind('<');
        std::size_t end = 0;
        if (cp != std::string_view::npos)
        {
            const std::size_t space = references.find(' ', cp + 1);
            end = (space == std::string_view::npos ? references.size() : space) - 1;
        }
        while (cp != std::string_view::npos)
        {
            while (end >= cp && end > 0 &&
                   (static_cast<unsigned char>(references[end]) <= ' ' || references[end] == ','))
            {
                end--;
            }
            if (end <= cp)
            {
                break;
            }
            // Quit parsing references if this one is garbage.
            std::string_view msg_id = valid_message_id(references.substr(cp, end - cp + 1));
            if (msg_id.empty())
            {
                break;
            }
            // Dump all domains that end in '.', such as "..." & "1@DEL."
            if (msg_id[msg_id.size() - 2] == '.')
            {
                break;
            }
            if (msg_id.back() == '>')
            {
                ap = get_article(msg_id);
            }
            else
            {
                std::string fixed_msg_id{msg_id};
                fixed_msg_id.back() = '>';
                ap = get_article(fixed_msg_id);
            }
            chain_autofl |= ap->m_auto_flags;
            if (ap->m_subj == m_subj)
            {
                subj_autofl |= ap->m_auto_flags;
            }

            // Check for duplicates on the reference line.  Brand-new data has
            // no date.  Data we just allocated earlier on this line has a
            // date but no subj.  Special-case the article itself, since it
            // does have a subj.
            if ((ap->m_date && !ap->m_subj) || ap == this)
            {
                ap = prev;
                if (ap == this)
                {
                    ap = nullptr;
                }
                goto next;
            }

            // When we're doing late processing of In-Reply-To: lines, we may
            // have to move an article from an old position.
            if (rethreading && prev->m_subj)
            {
                unlink_child(prev);
            }
            prev->m_parent = ap;
            prev->link_child();
            if (ap->m_subj)
            {
                break;
            }

            ap->m_date = m_date;
            prev = ap;
next:
            if (cp > 0)
            {
                end = cp - 1;
                cp = references.rfind('<', end);
            }
            else
            {
                cp = std::string_view::npos;
            }
        }
        if (!ap)
        {
            goto no_references;
        }

        // Check if we ran into anybody that was already linked.  If so, we
        // just use their thread.
        if (ap->m_subj)
        {
            // See if this article spans the gap between what we thought
            // were two different threads.
            if (m_subj->m_thread != ap->m_subj->m_thread)
            {
                merge_threads(ap->m_subj, m_subj);
            }
        }
        else
        {
            // We didn't find anybody we knew, so either create a new thread
            // or use the article's thread if it was previously faked.
            ap->m_subj = m_subj;
            ap->link_child();
        }
        // Set the subj of faked articles we created as references.
        for (ap = m_parent; ap && !ap->m_subj; ap = ap->m_parent)
        {
            ap->m_subj = m_subj;
        }

        // Make sure we didn't circularly link to a child article(!), by
        // ensuring that we run off the top before we run into ourself.
        while (ap && ap->m_parent != this)
        {
            ap = ap->m_parent;
        }
        if (ap)
        {
            // Ugh.  Someone's tweaked reference line with an incorrect
            // article-order arrived first, and one of our children is
            // really one of our ancestors. Cut off the bogus child branch
            // right where we are and link it to the thread.
            unlink_child(ap);
            ap->m_parent = nullptr;
            ap->link_child();
        }
    }
    else
    {
no_references:
        // The article has no references.  Either turn it into a new thread
        // or re-attach the fleshed-out article to its old thread.  Don't
        // touch it at all unless this is the first attempt at threading it.
        if (!rethreading)
        {
            link_child();
        }
    }
    if (!(m_flags & AF_CACHED))
    {
        cache_article();
    }
    AutoKillFlags thread_autofl = chain_autofl;
    if (g_sel.mode == SM_THREAD)
    {
        Subject* sp = m_subj->m_thread_link;
        while (sp != m_subj)
        {
            if (sp->m_articles)
            {
                thread_autofl |= sp->m_articles->m_auto_flags;
            }
            sp = sp->m_thread_link;
        }
    }
    subj_autofl |= m_subj->m_articles->m_auto_flags;

    perform_auto_flags(thread_autofl, subj_autofl, chain_autofl);
}

// Link an article to its parent article.  If its parent pointer is zero,
// link it to its thread.  Sorts siblings by date.
void Article::link_child()
{
    Article* ap;

    if (!(ap = m_parent))
    {
        Subject* sp = m_subj;
        ap = sp->m_thread;
        if (!ap || m_date < ap->m_date)
        {
            do
            {
                sp->m_thread = this;
                sp = sp->m_thread_link;
            } while (sp != m_subj);
            m_sibling = ap;
        }
        else
        {
            goto sibling_search;
        }
    }
    else
    {
        ap = ap->m_child1;
        if (!ap || m_date < ap->m_date)
        {
            m_sibling = ap;
            m_parent->m_child1 = this;
        }
        else
        {
sibling_search:
            while (ap->m_sibling && ap->m_sibling->m_date <= m_date)
            {
                ap = ap->m_sibling;
            }
            m_sibling = ap->m_sibling;
            ap->m_sibling = this;
        }
    }
}

// Fit the date in <max> chars.
std::string Article::compress_date(int size) const
{
    if (size <= 0)
    {
        return {};
    }

    const char *date = std::ctime(&m_date);
    if (date == nullptr)
    {
        return {};
    }

    std::string_view date_text{date};
    date_text = date_text.substr(0, std::min(date_text.size(), static_cast<std::size_t>(size)));
    if (const std::size_t newline = date_text.find('\n'); newline != std::string_view::npos)
    {
        date_text = date_text.substr(0, newline);
    }
    return std::string{date_text};
}

void Article::check_for_near_subj()
{
    g_subj.check_for_near_subj(m_subj);
}

// The article turned out to be a duplicate, so remove it from the cached
// list and possibly destroy the subject (should only happen if the data
// was corrupt and the duplicate id got a different subject).
//
void Article::uncache_article(bool remove_empties)
{
    if (m_subj)
    {
        if (all_bits(m_flags, AF_CACHED | AF_EXISTS))
        {
            Article *next = m_subj->m_articles;
            if (next == this)
            {
                m_subj->m_articles = m_subj_next;
            }
            else
            {
                while (next)
                {
                    Article *ap2 = next->m_subj_next;
                    if (ap2 == this)
                    {
                        next->m_subj_next = m_subj_next;
                        break;
                    }
                    next = ap2;
                }
            }
        }
        if (remove_empties && !m_subj->m_articles)
        {
            g_subj.remove_empty(m_subj);
            m_subj = nullptr;
        }
    }
    m_flags2 |= AF2_BOGUS;
    one_missing();
}

// subj not yet allocated, so we can tweak it first
//
void Article::set_subj_line(std::string_view subj)
{
    std::string_view subj_start;

    if (subject_has_re(subj, subj_start))
    {
        m_flags |= AF_HAS_RE;
    }
    std::string      decoded_subject = decode_header(subj_start);
    std::string_view stripped_subject{decoded_subject};

    // Do the Re:-stripping over again, just in case it was encoded.
    if (subject_has_re(decoded_subject, stripped_subject))
    {
        m_flags |= AF_HAS_RE;
    }

    std::string new_subj{"Re: "};
    new_subj += stripped_subject;

    const std::string_view new_key = stripped_subject;
    if (m_subj && m_subj->stripped_view() == new_key)
    {
        return;
    }

    if (m_subj)
    {
        // This only happens when we freshen truncated subjects
        g_subj.rekey(m_subj, new_subj);
    }
    else
    {
        m_subj = g_subj.find_or_create(std::move(new_subj), new_key);
    }
}

void Article::set_cached_line(int which_line, std::string_view line)
{
    const auto parse_count = [](std::string_view text)
    {
        const std::string_view::const_iterator first = std::find_if_not(
            text.begin(), text.end(), [](char ch) { return std::isspace(static_cast<unsigned char>(ch)); });
        text.remove_prefix(static_cast<std::size_t>(first - text.begin()));

        long value{};
        if (!text.empty())
        {
            (void) std::from_chars(text.data(), text.data() + text.size(), value);
        }
        return value;
    };

    // SUBJ_LINE is handled specially above
    switch (which_line)
    {
    case FROM_LINE:
    {
        m_from = decode_header(line);
        break;
    }

    case XREF_LINE:
    {
        // Exclude an xref for just this group or "(none)".
        const std::size_t first_colon = line.find(':');
        if (first_colon == std::string_view::npos || line.find(':', first_colon + 1) == std::string_view::npos)
        {
            m_xrefs = "";
        }
        else
        {
            m_xrefs = std::string{line};
        }
        break;
    }

    case MSG_ID_LINE:
        m_msg_id = std::string{line};
        break;

    case LINES_LINE:
        m_lines = parse_count(line);
        break;

    case BYTES_LINE:
        m_bytes = parse_count(line);
        break;
    }
}

// Mark an article as read in this newsgroup and possibly chase xrefs.
// Don't call this on missing articles.
//
// TODO: decouple from s_chase_count
//
void Article::set_read()
{
    one_less();
    if (!g_olden_days && has_xrefs() && !(m_flags & AF_K_CHASE))
    {
        m_flags |= AF_K_CHASE;
        s_chase_count++;
    }
}

// mark article as read.  If article is cross-referenced to other
// newsgroups, mark them read there also.
//
// TODO: decouple from s_chase_count
//
void Article::mark_as_read()
{
    one_less();
    if (has_xrefs() && !(m_flags & AF_K_CHASE))
    {
        m_flags |= AF_K_CHASE;
        s_chase_count++;
    }
    g_check_count++; // get more worried about crashes
}

// Calculate the subject letter representation.  "Place-holder" nodes
// are marked with a ' ', others get a letter in the sequence:
//      ' ', '1'-'9', 'A'-'Z', 'a'-'z', '+'
//
// TODO: decouple from s_letters
char Article::thread_letter()
{
    int subj = m_subj->m_misc;

    if (!(m_flags & AF_CACHED) &&
        (g_abs_first < g_cache.first_cached || g_cache.last_cached < g_last_art || !g_cache.cached_all_in_range))
    {
        return '?';
    }
    if (!(m_flags & AF_EXISTS))
    {
        return ' ';
    }
    return s_letters[subj > 9 + 26 + 26 ? 9 + 26 + 26 : subj];
}
