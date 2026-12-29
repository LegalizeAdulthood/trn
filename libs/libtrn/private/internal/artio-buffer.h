/* artio-buffer.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_ARTIO_BUFFER_H
#define TRN_ARTIO_BUFFER_H

#include <config/common.h>

#include <cstddef>

static constexpr std::size_t INITIAL_ART_BUF_SIZE{8 * 1024};
static constexpr std::size_t ART_BUF_GROWTH{LINE_BUF_LEN * 4};

#endif
