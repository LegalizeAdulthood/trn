/* trn/artio.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_ARTIO_H
#define TRN_ARTIO_H

#include <config/typedef.h>
#include <trn/ArticleInput.h>
#include <trn/PresentationBuffer.h>

#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>

enum : char
{
    WRAPPED_NL = '\003'
};

inline bool at_nl(char c)
{
    return c == '\n' || c == WRAPPED_NL;
}

extern ArticleInput    g_art_input;
extern char            g_wrapped_nl;
extern int             g_word_wrap_offset; // right-hand column size (0 is off)

extern PresentationBuffer g_art_buf;

class PreserveArticleBuffer
{
public:
    PreserveArticleBuffer();
    ~PreserveArticleBuffer();
    PreserveArticleBuffer(const PreserveArticleBuffer &) = delete;
    PreserveArticleBuffer &operator=(const PreserveArticleBuffer &) = delete;

private:
    std::string     m_buffer;
    ArticlePosition m_position;
    ArticlePosition m_seek;
    ArticlePosition m_length;
};

std::FILE *art_open(ArticleNum art_num, ArticlePosition pos);
void art_close();
int seek_art(ArticlePosition pos);
ArticlePosition tell_art();
ArticlePosition ftell_art();
bool            read_art(std::string &line);
int             seek_art_buf(ArticlePosition pos);
bool            read_art_buf(std::string &line, bool view_inline);
char            *read_art_buf_raw(bool view_inline);
std::string_view art_buf_view(ArticlePosition pos);

#endif
