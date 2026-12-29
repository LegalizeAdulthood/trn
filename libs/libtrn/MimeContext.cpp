/* MimeContext.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/MimeContext.h>

void MimeContext::init_sections()
{
    while (pop_section())
    {
    }
    section->mime_clear_struct();
    state = NOT_MIME;
}

void MimeContext::push_section()
{
    MimeSection *mp = new MimeSection{};
    mp->m_prev = section;
    section = mp;
}

void MimeContext::unwind_sections(const MimeSection *boundary, const MimeSection *other_boundary)
{
    while (section != nullptr && section != boundary && section != other_boundary)
    {
        MimeSection *previous = section->m_prev;
        section->mime_clear_struct();
        delete section;
        section = previous;
    }
}

bool MimeContext::pop_section()
{
    MimeSection *mp = section->m_prev;
    if (mp)
    {
        section->mime_clear_struct();
        delete section;
        section = mp;
        state = section->m_type;
        return true;
    }
    state = article.m_type;
    return false;
}
