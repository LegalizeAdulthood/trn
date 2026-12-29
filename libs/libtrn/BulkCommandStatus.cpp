/* BulkCommandStatus.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/BulkCommandStatus.h>

#include <cctype>
#include <config/common.h>
#include <cstdio>
#include <ctime>
#include <fmt/format.h>
#include <string>
#include <trn/artio.h>
#include <trn/cache.h>
#include <trn/charsubst.h>
#include <trn/intrp.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/Subject.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/utf.h>
#include <trn/util.h>
#include <util/util2.h>

static void skip_past_pipe(std::string_view &text)
{
    const std::size_t pipe = text.find('|');
    text.remove_prefix(pipe == std::string_view::npos ? text.size() : pipe + 1);
}

static void append_until_pipe(std::string &out, std::string_view &text)
{
    const std::size_t pipe = text.find('|');
    const std::size_t count = pipe == std::string_view::npos ? text.size() : pipe;
    out += text.substr(0, count);
    text.remove_prefix(count);
}

static void skip_separator(std::string_view &text)
{
    if (!text.empty())
    {
        text.remove_prefix(1);
    }
}

static void output_change(std::string &out, long num, std::string_view obj_type, std::string_view modifier,
                          std::string_view action)
{
    bool neg;

    if (num < 0)
    {
        num *= -1;
        neg = true;
    }
    else
    {
        neg = false;
    }

    if (!out.empty())
    {
        out += ", ";
    }
    out += std::to_string(num);
    out += ' ';
    if (!obj_type.empty())
    {
        out += obj_type;
        out += plural(num);
        out += ' ';
    }
    std::string_view text = modifier;
    if (!text.empty())
    {
        out += ' ';
        if (num != 1)
        {
            skip_past_pipe(text);
        }
        append_until_pipe(out, text);
        out += ' ';
    }
    text = action;
    if (!neg)
    {
        skip_past_pipe(text);
    }
    append_until_pipe(out, text);
    skip_separator(text);
    if (neg)
    {
        skip_past_pipe(text);
    }
    out += text;
}

void BulkCommandStatus::init(int cnt)
{
    perform_count = 0;
    g_error_occurred = false;
    g_subj_line = std::nullopt;
    g_page_line = 1;
    performed_article_loop = true;

    prior_count = 0;
    prior_now = 0;
    sel = g_selected_count;
    start_count = cnt;
    missing = g_missing_count;

    g_progress.count = 0;
    g_progress.place = 0;
    g_progress.chars = "v>^<";
}

void BulkCommandStatus::status(int cnt, int spin)
{
    if (!(++g_progress.count % spin))
    {
        std::putchar(g_progress.chars[++g_progress.place % g_progress.chars.size()]);
        backspace();
        std::fflush(stdout);
    }

    if (perform_count == prior_count)
    {
        return;
    }

    std::time_t now = std::time(nullptr);
    if (now - prior_now < 2)
    {
        return;
    }

    prior_now = now;
    prior_count = perform_count;

    long missing = g_missing_count - this->missing;
    long kills = start_count - cnt - missing;
    long sels = g_selected_count - sel;

    if (!(kills | sels))
    {
        return;
    }

    carriage_return();
    if (perform_count != sels && perform_count != -sels && perform_count != kills && perform_count != -kills)
    {
        fmt::print("M:{} ", perform_count);
    }
    if (kills)
    {
        fmt::print("K:{} ", kills);
    }
    if (sels)
    {
        fmt::print("S:{} ", sels);
    }
    erase_eol();
    std::fflush(stdout);
}

int BulkCommandStatus::end(long cnt, std::string_view obj_type)
{
    bool article_status = !obj_type.empty() && obj_type.front() == 'a';

    g_msg.clear();
    if (perform_count == 0)
    {
        g_msg = "No ";
        g_msg += obj_type;
        g_msg += "s affected.";
        return 0;
    }

    long missing = g_missing_count - this->missing;
    long kills = start_count - cnt - missing;
    long sels = g_selected_count - sel;

    if (!performed_article_loop)
    {
        output_change(g_msg, (long) perform_count, g_sel.mode == SM_THREAD ? "thread" : "subject", {}, "ERR|match|ed");
    }
    else if (perform_count != sels && perform_count != -sels //
             && perform_count != kills && perform_count != -kills)
    {
        output_change(g_msg, (long) perform_count, obj_type, {}, "ERR|match|ed");
        obj_type = {};
    }
    if (kills)
    {
        output_change(g_msg, kills, obj_type, {}, article_status ? "un||killed" : "more|less|");
        obj_type = {};
    }
    if (sels)
    {
        output_change(g_msg, sels, obj_type, {}, "de||selected");
        obj_type = {};
    }
    if (article_status && missing > 0)
    {
        g_msg += '(';
        output_change(g_msg, missing, obj_type, "was|were", "ERR|missing|");
        g_msg += ')';
    }

    g_msg += ".";

    // If we only selected/deselected things, return 1, else 2
    return (kills | missing) == 0 ? 1 : 2;
}
