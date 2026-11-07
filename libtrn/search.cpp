/* search.cpp
 */

// string search routines

// Copyright (c) 1981,1980 James Gosling
// Copyright (c) 2026, Richard Thomson

// Modified Aug. 12, 1981 by Tom London to include regular expressions
// as in ed.  RE stuff hacked over by jag to correct a few major problems,
// mainly dealing with searching within the buffer rather than copying
// each line to a separate array.  Newlines can now appear in RE's
//
// Ripped to shreds and glued back together to make a search package,
// July 6, 1984, by Larry Wall. (If it doesn't work, it's probably my fault.)
// Changes include:
//      Buffer, window, and mlisp stuff gone.
//      Translation tables reduced to 1 table.
//      Expression buffer is now dynamically allocated.
//      Character classes now implemented with a bitmap.
// Modified by David Canzi, Apr 1997:
//      Check bounds on alternatives array.
//      Correct spurious matching, eg. /: re: .*\bfoo/ matched ": re: bar".
//

#include <trn/search.h>

void search_init()
{
}
