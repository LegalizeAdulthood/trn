/* trn/PreserveArticleBuffer.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_PRESERVE_ARTICLE_BUFFER_H
#define TRN_PRESERVE_ARTICLE_BUFFER_H

#include <config/typedef.h>

#include <string>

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

#endif
