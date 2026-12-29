/* PreserveArticleBuffer.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/PreserveArticleBuffer.h>

#include <trn/artio.h>
#include <trn/PresentationBuffer.h>

#include <utility>

PreserveArticleBuffer::PreserveArticleBuffer() :
    m_buffer{std::move(g_art_buf.bytes)},
    m_position{g_art_buf.pos()},
    m_seek{g_art_buf.seek()},
    m_length{g_art_buf.len()}
{
    g_art_buf.clear_art_buf();
}

PreserveArticleBuffer::~PreserveArticleBuffer()
{
    g_art_buf.bytes = std::move(m_buffer);
    g_art_buf.position = m_position;
    g_art_buf.set_seek(m_seek);
    g_art_buf.length = m_length;
}
