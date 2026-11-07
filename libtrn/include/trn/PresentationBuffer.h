/* trn/PresentationBuffer.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_PRESENTATION_BUFFER_H
#define TRN_PRESENTATION_BUFFER_H

#include <config/typedef.h>

#include <cstddef>
#include <string>
#include <string_view>

struct PresentationBuffer
{
    void            init();
    void            final();
    void            clear_art_buf();
    bool            empty();
    bool            at_end();
    ArticlePosition pos();
    ArticlePosition len();
    ArticlePosition seek();
    void            set_seek(ArticlePosition pos);
    ArticlePosition article_pos();
    ArticlePosition size_from_raw(ArticlePosition raw_art_size);

    // TODO: private
    char       *data();
    std::size_t offset(const char *ptr);
    void        store_text(char *&buffer, std::size_t buff_offset, std::string_view text);

private:
    friend class PreserveArticleBuffer;
    friend int              seek_art_buf(ArticlePosition pos);
    friend char            *read_art_buf_raw(bool view_inline);
    friend std::string_view art_buf_view(ArticlePosition pos);

    std::string     bytes;
    ArticlePosition position{};
    ArticlePosition seek_pos{};
    ArticlePosition length{};
};

#endif
