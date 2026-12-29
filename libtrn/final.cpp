/* final.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/final.h>

#include <config/common.h>
#include <config/fdio.h>
#include <nntp/nntpclient.h>
#include <nntp/nntpinit.h>
#include <trn/bits.h>
#include <trn/change_dir.h>
#include <trn/color.h>
#include <trn/datasrc.h>
#include <trn/intrp.h>
#include <trn/kfile.h>
#include <trn/ng.h>
#include <trn/nntp.h>
#include <trn/rcstuff.h>
#include <trn/scoresave.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/util.h>
#include <util/env.h>

#include <fmt/format.h>

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

#ifdef HAS_SIGBLOCK
#ifndef sigmask
#define sigmask(m)      (1 << ((m)-1))
#endif
#endif

bool g_panic{};       // we got hung up or something-- so leave tty alone
bool g_doing_ng{};    // do we need to reconstitute current rc line?
char g_int_count{};   // how many interrupts we've had
bool g_bos_on_stop{}; // set when handling the stop signal would leave the screen a mess

static void pipe_catcher(int signo);

void final_init()
{
#ifdef SIGTSTP
    std::signal(SIGTSTP, stop_catcher); // job control signals
    std::signal(SIGTTOU, stop_catcher); // job control signals
    std::signal(SIGTTIN, stop_catcher); // job control signals
#endif

    std::signal(SIGINT, int_catcher); // always catch interrupts
#ifdef SIGHUP
    std::signal(SIGHUP, sig_catcher); // and hangups
#endif
#ifdef SIGWINCH
    std::signal(SIGWINCH, winch_catcher);
#endif
#ifdef SIGPIPE
    std::signal(SIGPIPE, pipe_catcher);
#endif

#ifndef lint
#ifdef SIGEMT
    std::signal(SIGEMT, SIG_IGN); // Ignore EMT signals from old [t]rn's
#endif
#endif

#ifdef DEBUG
    // sometimes we WANT a core dump
    if (g_debug & DEB_COREDUMPSOK)
        return;
#endif
    std::signal(SIGILL, sig_catcher);
#ifdef SIGTRAP
    std::signal(SIGTRAP, sig_catcher);
#endif
    std::signal(SIGFPE, sig_catcher);
#ifdef SIGBUS
    std::signal(SIGBUS, sig_catcher);
#endif
    std::signal(SIGSEGV, sig_catcher);
#ifdef SIGSYS
    std::signal(SIGSYS, sig_catcher);
#endif
    std::signal(SIGTERM, sig_catcher);
#ifdef SIGXCPU
    std::signal(SIGXCPU, sig_catcher);
#endif
#ifdef SIGXFSZ
    std::signal(SIGXFSZ, sig_catcher);
#endif
}

[[noreturn]] //
void finalize(int status)
{
    g_saved_scores.save_file(); // save any scores from memory to disk
    g_kill_store.update_thread_kill_file();
    g_color.deefault();
    termlib_reset();
    if (g_bizarre)
    {
        reset_tty();
    }
    g_mouse.off(); // turn off mouse tracking (if on)
    std::fflush(stdout);

    change_dir(g_tmp_dir);
    if (!g_check_flag)
    {
        unuse_multirc(g_multirc);
    }
    data_source_finalize();
    std::error_code error;
    for (int i = 0; i < MAX_NNTP_ARTICLES; i++)
    {
        fs::remove(nntp_tmp_name(i), error);
    }
    cleanup_nntp();
    if (!g_head_name.empty())
    {
        fs::remove(g_head_name, error);
    }
    if (status < 0)
    {
        std::signal(SIGILL, SIG_DFL);
#ifdef HAS_SIGBLOCK
        sigsetmask(sigblock(0) & ~(sigmask(SIGILL) | sigmask(SIGIOT)));
#endif
        std::abort();
    }
#ifdef RESTORE_ORIGDIR
    if (!g_orig_dir.empty())
    {
        change_dir(g_orig_dir);
    }
#endif
    std::exit(status);
}

// come here on interrupt

void int_catcher(int dummy)
{
    std::signal(SIGINT, int_catcher);
#ifdef DEBUG
    if (g_debug)
    {
        write(2,"int_catcher\n",12);
    }
#endif
    if (!g_waiting)
    {
        if (g_int_count++)              // was there already an interrupt?
        {
            if (g_int_count == 3 || g_int_count > 5)
            {
                write(2,"\nBye-bye.\n",10);
                sig_catcher(0);         // emulate the other signals
            }
            write(2,"\n(Interrupt -- one more to kill trn)\n",37);
        }
    }
}

// come here on signal other than interrupt, stop, or cont

void sig_catcher(int signo)
{
    static const char *signame[]{"",
                                 "HUP",
                                 "INT",
                                 "QUIT",
                                 "ILL",
                                 "TRAP",
                                 "IOT",
                                 "EMT",
                                 "FPE",
                                 "KILL",
                                 "BUS",
                                 "SEGV",
                                 "SYS",
                                 "PIPE",
                                 "ALRM",
                                 "TERM",
                                 "???"
#ifdef SIGTSTP
                                 ,
                                 "STOP",
                                 "TSTP",
                                 "CONT",
                                 "CHLD",
                                 "TTIN",
                                 "TTOU",
                                 "TINT",
                                 "XCPU",
                                 "XFSZ"
#ifdef SIGPROF
                                 ,
                                 "VTALARM",
                                 "PROF"
#endif
#endif
    };

#ifdef DEBUG
    if (g_debug)
    {
        fmt::print("\nSIG{}--.newsrc not restored in debug\n", signame[signo]);
        finalize(-1);
    }
#endif
    if (g_panic)
    {
#ifdef HAS_SIGBLOCK
        sigsetmask(sigblock(0) & ~(sigmask(SIGILL) | sigmask(SIGIOT)));
#endif
        std::abort();
    }
    (void) std::signal(SIGILL, SIG_DFL);
    g_panic = true;                     // disable terminal I/O
    if (g_doing_ng)                     // need we reconstitute rc line?
    {
        yank_back();
        bits_to_rc();                   // then do so (hope this works)
    }
    g_doing_ng = false;
    if (!write_newsrcs(g_multirc))      // write anything that's changed
    {
        // TODO: get_old_newsrcs(g_multirc);  ??
    }
    g_kill_store.update_thread_kill_file();

#ifdef SIGHUP
    if (signo != SIGHUP)
#endif
    {
        if (g_verbose)
        {
            fmt::print("\nCaught {}{}--.newsrc restored\n", signo ? "a SIG" : "an internal error", signame[signo]);
        }
        else
        {
            fmt::print("\nSignal {}--bye bye\n", signo);
        }
    }
    switch (signo)
    {
#ifdef SIGBUS
    case SIGBUS:
#endif
    case SIGILL:
    case SIGSEGV:
        finalize(-signo);
    }
    finalize(1);                                // and blow up
}

static void pipe_catcher(int signo)
{
#ifdef SIGPIPE
    ;// TODO: we lost the current nntp connection
    std::signal(SIGPIPE, pipe_catcher);
#endif
}

// come here on stop signal

#ifdef SIGTSTP
void stop_catcher(int signo)
{
    if (!g_waiting)
    {
        g_mouse.off();
        checkpoint_newsrcs();   // good chance of crash while stopped
        if (g_bos_on_stop)
        {
            goto_xy(0, g_tc_LINES-1);
            std::putchar('\n');
        }
        termlib_reset();
        reset_tty();              // this is the point of all this
#ifdef DEBUG
        if (g_debug)
        {
            write(2,"stop_catcher\n",13);
        }
#endif
        std::fflush(stdout);
        std::signal(signo, SIG_DFL); // enable stop
#ifdef HAS_SIGBLOCK
        sigsetmask(sigblock(0) & ~(1 << (signo-1)));
#endif
        kill(0,signo);          // and do the stop
        save_tty();
#ifdef MAILCALL
        g_mail_count = 0;                    // force recheck
#endif
        if (!g_panic)
        {
            if (!g_waiting)
            {
                termlib_init();
                no_echo();                      // set no echo
                cr_mode();                      // set cbreak mode
                request_refresh();              // cause a refresh
                                                // (defined only if TIOCSTI defined)
                errno = 0;                      // needed for getcmd
            }
        }
        g_mouse.check();
    }
    std::signal(signo, stop_catcher); // disable the stop
}
#endif
