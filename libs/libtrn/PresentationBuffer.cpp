/* PresentationBuffer.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/PresentationBuffer.h>

#include <internal/artio-buffer.h>

#include <trn/artstate.h>
#include <trn/head.h>

void PresentationBuffer::init()
{
    bytes.assign(INITIAL_ART_BUF_SIZE, '\0');
    clear_art_buf();
}

void PresentationBuffer::final()
{
    bytes.clear();
    bytes.shrink_to_fit();
    position = ArticlePosition{};
    seek_pos = ArticlePosition{};
    length = ArticlePosition{};
}

void PresentationBuffer::clear_art_buf()
{
    if (!bytes.empty())
    {
        bytes.front() = '\0';
    }
    length = ArticlePosition{};
    seek_pos = ArticlePosition{};
    position = ArticlePosition{};
}

bool PresentationBuffer::empty()
{
    return bytes.empty() || bytes.front() == '\0';
}

bool PresentationBuffer::at_end()
{
    return position == length;
}

ArticlePosition PresentationBuffer::pos()
{
    return position;
}

ArticlePosition PresentationBuffer::len()
{
    return length;
}

ArticlePosition PresentationBuffer::seek()
{
    return seek_pos;
}

void PresentationBuffer::set_seek(ArticlePosition pos)
{
    seek_pos = pos;
}

ArticlePosition PresentationBuffer::article_pos()
{
    return position + g_parsed_header.positions[PAST_HEADER].min_pos;
}

ArticlePosition PresentationBuffer::size_from_raw(ArticlePosition raw_art_size)
{
    if (!g_do_hiding)
    {
        return raw_art_size;
    }
    return raw_art_size - seek_pos + length + g_parsed_header.positions[PAST_HEADER].min_pos;
}

char *PresentationBuffer::data()
{
    return bytes.data();
}

std::size_t PresentationBuffer::offset(const char *ptr)
{
    return static_cast<std::size_t>(ptr - data());
}

void PresentationBuffer::store_text(char *&buffer, std::size_t buff_offset, std::string_view text)
{
    const std::size_t base = offset(buffer);
    const std::size_t required = base + buff_offset + text.size() + 2;
    if (bytes.size() < required)
    {
        bytes.resize(required + ART_BUF_GROWTH);
        buffer = data() + base;
    }
    text.copy(buffer + buff_offset, text.size());
    buffer[buff_offset + text.size()] = '\0';
}
