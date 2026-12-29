/* SubjectIndex.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/SubjectIndex.h>

#include <internal/cache-internal.h>

#include <trn/cache.h>
#include <trn/hash.h>
#include <trn/rt-process.h>
#include <trn/Subject.h>

#include <utility>

void SubjectIndex::clear()
{
    Subject *next;

    if (hash)
    {
        delete hash;
        hash = nullptr;
    }
    if (short_hash)
    {
        delete short_hash;
        short_hash = nullptr;
    }
    // Free all the subjects.
    for (Subject *sp = first; sp; sp = next)
    {
        next = sp->m_next;
        delete sp;
    }
    first = nullptr;
    last = nullptr;
    count = 0; // just to be sure
}

void SubjectIndex::clear_short_hash()
{
    if (short_hash)
    {
        delete short_hash;
        short_hash = nullptr;
    }
}

void SubjectIndex::check_for_near_subj(Subject *current_subj)
{
    Subject *sp;
    if (!short_hash)
    {
        short_hash = new HashTable(401, subject_cmp); // TODO: pick a better size
        sp = first;
    }
    else
    {
        sp = current_subj;
        if (sp->m_next)
        {
            sp = nullptr;
        }
    }
    while (sp)
    {
        const std::string_view subject_text = sp->stripped_view();
        if ((int) subject_text.size() >= g_join_subject_len && sp->m_thread)
        {
            Subject  *sp2;
            HashDatum data =
                g_hash_cursor.fetch(short_hash, subject_text.substr(0, static_cast<std::size_t>(g_join_subject_len)));
            if (!(sp2 = (Subject *) data.dat_ptr))
            {
                data.dat_ptr = (char *) sp;
                g_hash_cursor.store_last(data);
            }
            else if (sp->m_thread != sp2->m_thread)
            {
                merge_threads(sp2, sp);
            }
        }
        sp = sp->m_next;
    }
}

void SubjectIndex::remove_empty(const Subject *subj)
{
    const Subject *sp = subj;
    if (sp == first)
    {
        first = sp->m_next;
    }
    else
    {
        sp->m_prev->m_next = sp->m_next;
    }
    if (sp == last)
    {
        last = sp->m_prev;
    }
    else
    {
        sp->m_next->m_prev = sp->m_prev;
    }
    hash->erase(sp->stripped_view());
    delete sp;
    count--;
}

void SubjectIndex::splice_after(Subject *after, Subject *range_first, Subject *range_last)
{
    // Unlink the range from its current position.
    if (!range_first->m_prev)
    {
        first = range_last->m_next;
    }
    else
    {
        range_first->m_prev->m_next = range_last->m_next;
    }
    if (!range_last->m_next)
    {
        last = range_first->m_prev;
    }
    else
    {
        range_last->m_next->m_prev = range_first->m_prev;
    }
    // Link the range after the destination subject.
    range_first->m_prev = after;
    range_last->m_next = after->m_next;
    if (!after->m_next)
    {
        last = range_last;
    }
    else
    {
        after->m_next->m_prev = range_last;
    }
    after->m_next = range_first;
}

void SubjectIndex::set_order(const std::vector<Subject *> &order)
{
    first = order[0];
    first->m_prev = nullptr;
    Subject *const *lp = order.data();
    for (int i = count; --i; lp++)
    {
        lp[0]->m_next = lp[1];
        lp[1]->m_prev = lp[0];
    }
    last = lp[0];
    last->m_next = nullptr;
}

void SubjectIndex::rekey(Subject *subj, std::string &new_subj)
{
    HashDatum data;

    hash->erase(subj->stripped_view());
    subj->m_str = std::move(new_subj);
    data.dat_ptr = (char *) subj;
    hash->store(subj->stripped_view(), data);
}

Subject *SubjectIndex::find_or_create(std::string new_subj, std::string_view new_key)
{
    HashDatum data;
    Subject  *sp;

    data = g_hash_cursor.fetch(hash, new_key);
    if (!(sp = (Subject *) data.dat_ptr))
    {
        sp = new Subject{};
        count++;
        sp->m_prev = last;
        if (sp->m_prev != nullptr)
        {
            sp->m_prev->m_next = sp;
        }
        else
        {
            first = sp;
        }
        last = sp;
        sp->m_str = std::move(new_subj);
        sp->m_thread_link = sp;
        sp->m_flags = SF_NONE;

        data.dat_ptr = (char *) sp;
        g_hash_cursor.store_last(data);
    }
    return sp;
}

int subject_cmp(std::string_view key, HashDatum data)
{
    const auto            *subject = (Subject *) data.dat_ptr;
    const std::string_view subject_text = subject->stripped_view().substr(0, key.size());

    return key.compare(subject_text);
}
