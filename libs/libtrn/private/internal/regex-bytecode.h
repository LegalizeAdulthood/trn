/* regex-bytecode.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 1981,1980 James Gosling
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_REGEX_BYTECODE_H
#define TRN_REGEX_BYTECODE_H

#include <config/common.h>

enum
{
    BMAPSIZ = (127 / BITS_PER_BYTE + 1)
};

enum
{
    META_NULL = 64 // Bit is set in a meta-character defn to
                   //     indicate that the metacharacter can match
                   //     a null string.  advance() uses this.
};

// meta characters in the "compiled" form of a regular expression
#define CBRA (2 | META_NULL)     // \( -- begin bracket
#define CCHR 4                   // a vanilla character
#define CDOT 6                   // . -- match anything except a newline
#define CCL 8                    // [...] -- character class
#define NCCL 10                  // [^...] -- negated character class
#define CDOL (12 | META_NULL)    // $ -- matches the end of a line
#define CEND (14 | META_NULL)    // The end of the pattern
#define CKET (16 | META_NULL)    // \) -- close bracket
#define CBACK (18 | META_NULL)   // \N -- backreference to the Nth bracketed string
#define CIRC (20 | META_NULL)    // ^ matches the beginning of a line
#define WORD 32                  // matches word character \w
#define NWORD 34                 // matches non-word character \W
#define WBOUND (36 | META_NULL)  // matches word boundary \b
#define NWBOUND (38 | META_NULL) // matches non-(word boundary) \B

enum
{
    STAR = 01, // * -- Kleene star, repeats the previous
               //         REas many times as possible; the value
               //         ORs with the other operator types

};

#endif
