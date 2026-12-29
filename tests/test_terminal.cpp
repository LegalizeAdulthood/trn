// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <support/test_descriptors.h>
#include <tests/test_config.h>

#include <config/env.h>
#include <config/term_caps.h>
#include <config/terminal_mode.h>
#include <trn/artsrch.h>
#include <trn/final.h>
#include <trn/init.h>
#include <trn/ng.h>
#include <trn/opt.h>
#include <trn/smisc.h>
#include <trn/terminal.h>
#include <trn/univ.h>
#include <trn/util.h>

#include <gtest/gtest.h>

#include <cerrno>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>

namespace
{

namespace fs = std::filesystem;

void drain_macro_buffer()
{
    while (macro_pending())
    {
        (void) read_tty_char();
    }
}

class TerminalTest : public testing::Test
{
protected:
    void SetUp() override
    {
        m_old_errno = errno;
        m_old_general_mode = g_general_mode;
        m_old_mode = g_mode;
        m_old_term_line = g_term_line;
        m_old_term_col = g_term_col;
        m_old_int_count = g_int_count;
        m_old_erase_char = g_erase_char;
        m_old_kill_char = g_kill_char;
        m_old_tc_cr = g_tc_CR;
        m_old_tc_bc = g_tc_BC;
        m_old_tc_ce = g_tc_CE;
        m_old_tc_so = g_tc_SO;
        m_old_tc_se = g_tc_SE;
        m_old_s_default_cmd = g_s_default_cmd;
        m_old_univ_default_cmd = g_univ_default_cmd;
        m_old_verify = g_verify;
        errno = 0;
        g_int_count = 0;
        g_erase_char = '\b';
        g_kill_char = Ctl('U');
        g_tc_CR = m_carriage_return;
        g_tc_BC = m_backspace;
        g_tc_CE = m_erase_line;
        g_tc_SO = m_standout_start;
        g_tc_SE = m_standout_end;
        drain_macro_buffer();
    }

    void TearDown() override
    {
        drain_macro_buffer();
        errno = m_old_errno;
        g_general_mode = m_old_general_mode;
        g_mode = m_old_mode;
        g_term_line = m_old_term_line;
        g_term_col = m_old_term_col;
        g_int_count = m_old_int_count;
        g_erase_char = m_old_erase_char;
        g_kill_char = m_old_kill_char;
        g_tc_CR = m_old_tc_cr;
        g_tc_BC = m_old_tc_bc;
        g_tc_CE = m_old_tc_ce;
        g_tc_SO = m_old_tc_so;
        g_tc_SE = m_old_tc_se;
        g_s_default_cmd = m_old_s_default_cmd;
        g_univ_default_cmd = m_old_univ_default_cmd;
        g_verify = m_old_verify;
    }

    char m_carriage_return[1]{};
    char m_backspace[2]{"\b"};
    char m_erase_line[1]{};
    char m_standout_start[1]{};
    char m_standout_end[1]{};

    int         m_old_errno{};
    GeneralMode m_old_general_mode{};
    MinorMode   m_old_mode{};
    int         m_old_term_line{};
    int         m_old_term_col{};
    char        m_old_int_count{};
    char        m_old_erase_char{};
    char        m_old_kill_char{};
    std::string_view m_old_tc_cr;
    std::string_view m_old_tc_bc;
    std::string_view m_old_tc_ce;
    std::string_view m_old_tc_so;
    std::string_view m_old_tc_se;
    bool        m_old_s_default_cmd{};
    bool        m_old_univ_default_cmd{};
    bool        m_old_verify{};
};

class MacroDisplayTest : public testing::Test
{
protected:
    void SetUp() override
    {
        m_old_int_count = g_int_count;
        m_old_erase_screen = g_erase_screen;
        m_old_tc_so = g_tc_SO;
        m_old_tc_se = g_tc_SE;
        m_old_tc_am = g_tc_AM;
        m_old_fire_is_out = g_fire_is_out;
        m_old_tc_lines = g_tc_LINES;
        m_old_tc_cols = g_tc_COLS;
        m_old_page_line = g_page_line;
        m_old_term_line = g_term_line;
        m_old_term_col = g_term_col;

        g_int_count = 0;
        g_erase_screen = false;
        g_tc_SO = m_standout_start;
        g_tc_SE = m_standout_end;
        g_tc_AM = false;
        g_tc_LINES = 100;
        g_tc_COLS = 80;
        g_page_line = 1;
        g_term_line = 0;
        g_term_col = 0;
    }

    void TearDown() override
    {
        g_int_count = m_old_int_count;
        g_erase_screen = m_old_erase_screen;
        g_tc_SO = m_old_tc_so;
        g_tc_SE = m_old_tc_se;
        g_tc_AM = m_old_tc_am;
        g_fire_is_out = m_old_fire_is_out;
        g_tc_LINES = m_old_tc_lines;
        g_tc_COLS = m_old_tc_cols;
        g_page_line = m_old_page_line;
        g_term_line = m_old_term_line;
        g_term_col = m_old_term_col;
    }

    char m_standout_start[5]{"<so>"};
    char m_standout_end[5]{"<se>"};

    char  m_old_int_count{};
    bool  m_old_erase_screen{};
    std::string_view m_old_tc_so;
    std::string_view m_old_tc_se;
    bool  m_old_tc_am{};
    int   m_old_fire_is_out{};
    int   m_old_tc_lines{};
    int   m_old_tc_cols{};
    int   m_old_page_line{};
    int   m_old_term_line{};
    int   m_old_term_col{};
};

class ChoiceInputTest : public MacroDisplayTest
{
protected:
    void SetUp() override
    {
        MacroDisplayTest::SetUp();
        drain_macro_buffer();

        m_old_last_pat = g_art_search.last_pat;
        m_old_art_do_read = g_art_search.do_read;
        m_old_art_how_much = g_art_search.how_much;
        m_old_tc_cr = g_tc_CR;
        m_old_tc_ce = g_tc_CE;
        g_tc_CR = m_carriage_return;
        g_tc_CE = m_erase_line;
    }

    void TearDown() override
    {
        drain_macro_buffer();
        g_art_search.last_pat = m_old_last_pat;
        g_art_search.do_read = m_old_art_do_read;
        g_art_search.how_much = m_old_art_how_much;
        g_tc_CR = m_old_tc_cr;
        g_tc_CE = m_old_tc_ce;
        MacroDisplayTest::TearDown();
    }

    char m_carriage_return[5]{"<cr>"};
    char m_erase_line[5]{"<ce>"};

    std::string m_old_last_pat;
    bool        m_old_art_do_read{};
    ArtScope    m_old_art_how_much{};
    std::string_view m_old_tc_cr;
    std::string_view m_old_tc_ce;
};

class MouseBarTest : public testing::Test
{
protected:
    void SetUp() override
    {
        drain_macro_buffer();

        m_old_univ_sel_btns = g_univ_sel_btns;
        m_old_mouse_bar_cnt = g_mouse.bar_cnt;
        m_old_mouse_bar_width = g_mouse.bar_width;
        m_old_use_mouse = g_mouse.use_mouse;
        m_old_general_mode = g_general_mode;
        m_old_mode = g_mode;
        m_old_tc_lines = g_tc_LINES;
        m_old_tc_cols = g_tc_COLS;
        m_old_term_line = g_term_line;
        m_old_term_col = g_term_col;
        m_old_tc_cm = g_tc_CM;
        m_old_tc_bc = g_tc_BC;
        m_old_tc_up = g_tc_UP;
        m_old_tc_cr = g_tc_CR;
        m_old_tc_so = g_tc_SO;
        m_old_tc_se = g_tc_SE;

        g_univ_sel_btns.clear();
        g_mouse.bar_cnt = 0;
        g_mouse.bar_width = 0;
        g_mouse.use_mouse = true;
        g_general_mode = GM_SELECTOR;
        g_mode = MM_UNIVERSAL;
        g_tc_LINES = 24;
        g_tc_COLS = 80;
        g_term_line = 23;
        g_term_col = 67;
        g_tc_CM = m_cursor_motion;
        g_tc_BC = m_backspace;
        g_tc_UP = m_cursor_up;
        g_tc_CR = m_carriage_return;
        g_tc_SO = m_standout_start;
        g_tc_SE = m_standout_end;
    }

    void TearDown() override
    {
        drain_macro_buffer();
        g_mouse.off();
        g_univ_sel_btns = m_old_univ_sel_btns;
        g_mouse.bar_cnt = m_old_mouse_bar_cnt;
        g_mouse.bar_width = m_old_mouse_bar_width;
        g_mouse.use_mouse = m_old_use_mouse;
        g_general_mode = m_old_general_mode;
        g_mode = m_old_mode;
        g_tc_LINES = m_old_tc_lines;
        g_tc_COLS = m_old_tc_cols;
        g_term_line = m_old_term_line;
        g_term_col = m_old_term_col;
        g_tc_CM = m_old_tc_cm;
        g_tc_BC = m_old_tc_bc;
        g_tc_UP = m_old_tc_up;
        g_tc_CR = m_old_tc_cr;
        g_tc_SO = m_old_tc_so;
        g_tc_SE = m_old_tc_se;
    }

    MouseButtonList m_old_univ_sel_btns;
    int             m_old_mouse_bar_cnt{};
    int             m_old_mouse_bar_width{};
    bool            m_old_use_mouse{};
    GeneralMode     m_old_general_mode{};
    MinorMode       m_old_mode{};
    int             m_old_tc_lines{};
    int             m_old_tc_cols{};
    int             m_old_term_line{};
    int             m_old_term_col{};
    std::string_view m_old_tc_cm;
    std::string_view m_old_tc_bc;
    std::string_view m_old_tc_up;
    std::string_view m_old_tc_cr;
    std::string_view m_old_tc_so;
    std::string_view m_old_tc_se;
    char            m_cursor_motion[1]{};
    char            m_backspace[1]{};
    char            m_cursor_up[1]{};
    char            m_carriage_return[1]{};
    char            m_standout_start[5]{"<so>"};
    char            m_standout_end[5]{"<se>"};
};

class XMouseInitTest : public testing::Test
{
protected:
    void SetUp() override
    {
        m_old_can_home = g_can_home;
        m_old_use_threads = g_use_threads;
        m_old_use_mouse = g_mouse.use_mouse;
        m_old_xterm_mouse = get_env_var(XTERM_MOUSE_ENV);

        g_can_home = true;
        g_use_threads = true;
        g_mouse.use_mouse = false;
        unset_env_var(XTERM_MOUSE_ENV);
    }

    void TearDown() override
    {
        g_can_home = m_old_can_home;
        g_use_threads = m_old_use_threads;
        g_mouse.use_mouse = m_old_use_mouse;
        restore_env(XTERM_MOUSE_ENV, m_old_xterm_mouse);
    }

private:
    static constexpr std::string_view XTERM_MOUSE_ENV{"XTERMMOUSE"};

    static void restore_env(std::string_view name, const std::string &value)
    {
        if (value.empty())
        {
            unset_env_var(name);
        }
        else
        {
            set_env_var(name, value);
        }
    }

    bool        m_old_can_home{};
    bool        m_old_use_threads{};
    bool        m_old_use_mouse{};
    std::string m_old_xterm_mouse;
};

class MacroFileInitTest : public TerminalTest
{
protected:
    void SetUp() override
    {
        TerminalTest::SetUp();
        const testing::TestInfo *test_info = testing::UnitTest::GetInstance()->current_test_info();
        m_output_dir = fs::path{TRN_TEST_TMP_DIR} / test_info->test_suite_name() / test_info->name();
        std::error_code error;
        fs::remove_all(m_output_dir, error);
        fs::create_directories(m_output_dir);

        m_old_use_threads = g_use_threads;
        m_old_auto_arrow_macros = g_auto_arrow_macros;
        m_old_rnmacro = get_env_var("RNMACRO");
        m_old_trnmacro = get_env_var("TRNMACRO");

        g_use_threads = false;
        g_auto_arrow_macros = 0;
        unset_env_var("TRNMACRO");
    }

    void TearDown() override
    {
        drain_macro_buffer();
        if (g_bizarre)
        {
            reset_tty();
        }
        restore_env("RNMACRO", m_old_rnmacro);
        restore_env("TRNMACRO", m_old_trnmacro);
        g_use_threads = m_old_use_threads;
        g_auto_arrow_macros = m_old_auto_arrow_macros;

        std::error_code error;
        fs::remove_all(m_output_dir, error);
        TerminalTest::TearDown();
    }

    static void restore_env(std::string_view name, const std::string &value)
    {
        if (value.empty())
        {
            unset_env_var(name);
        }
        else
        {
            set_env_var(name, value);
        }
    }

    fs::path    m_output_dir;
    bool        m_old_use_threads{};
    int         m_old_auto_arrow_macros{};
    std::string m_old_rnmacro;
    std::string m_old_trnmacro;
};

} // namespace

TEST_F(TerminalTest, getCommandExpandsMacroString)
{
    set_macro("~", "z");

    g_pushback.push('~');
    const std::string command = get_cmd();

    ASSERT_EQ(2, command.size());
    EXPECT_EQ('z', command[0]);
    EXPECT_EQ(FINISH_CMD, command[1]);
}

TEST_F(TerminalTest, finishCommandReturnsCompletedSeededCommand)
{
    push_string("7\n", 0);

    testing::internal::CaptureStdout();
    const std::string command = finish_command(":", true);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(":7", command);
    EXPECT_EQ(":7\n", output);
}

TEST_F(TerminalTest, finishCommandAppliesEraseCharacter)
{
    push_string("ab\b\n", 0);

    testing::internal::CaptureStdout();
    const std::string command = finish_command(":", true);
    testing::internal::GetCapturedStdout();

    EXPECT_EQ(":a", command);
}

#ifdef _WIN32
TEST_F(TerminalTest, tgotoStringFormatsWindowsCursorMotion)
{
    EXPECT_EQ("\033[8;4H", tgoto_string("\033[%d;%dH", 3, 7));
}
#endif

TEST_F(TerminalTest, macLineParsesExpandedKey)
{
    const std::string_view line{"^B q\n"};

    mac_line(line);

    g_pushback.push('\002');
    const std::string command = get_cmd();

    EXPECT_EQ('q', command[0]);
    EXPECT_EQ(FINISH_CMD, command[1]);
}

TEST_F(MacroFileInitTest, termSetLoadsMacroFile)
{
    const fs::path macro_file = m_output_dir / "rnmacro";
    std::ofstream{macro_file} << "^D y\n";
    set_env_var("RNMACRO", macro_file.generic_string());

    term_init();
    term_set();

    g_pushback.push('\004');
    const std::string command = get_cmd();

    EXPECT_EQ('y', command[0]);
    EXPECT_EQ(FINISH_CMD, command[1]);
}

TEST_F(TerminalTest, pushStringExpandsInInputOrderWithMacroBits)
{
    push_string("a^B", 0200);

    char command = read_tty_char();
    EXPECT_EQ(static_cast<unsigned char>('a' ^ 0200), static_cast<unsigned char>(command));

    command = read_tty_char();
    EXPECT_EQ(static_cast<unsigned char>('\002' ^ 0200), static_cast<unsigned char>(command));
}

#ifndef _WIN32
TEST_F(TerminalTest, aFailedTerminalQueryDoesNotReportPendingInput)
{
    const int saved_stdin = trn::testing::duplicate_descriptor(0);
    ASSERT_GE(saved_stdin, 0);
    EXPECT_EQ(0, trn::testing::close_descriptor(0));

    const bool pending = input_pending();

    EXPECT_FALSE(pending);

    EXPECT_EQ(0, trn::testing::redirect_descriptor(saved_stdin, 0));
    EXPECT_EQ(0, trn::testing::close_descriptor(saved_stdin));
}
#endif

TEST_F(TerminalTest, saveTypeaheadCopiesPendingInput)
{
    push_string("bc", 0);

    const std::string typeahead = save_typeahead();

    EXPECT_EQ("bc", typeahead);
    EXPECT_FALSE(macro_pending());
}

TEST_F(TerminalTest, pauseGetCommandReturnsPushedCommand)
{
    g_pushback.push('x');

    testing::internal::CaptureStdout();
    const int command = pause_get_cmd();
    testing::internal::GetCapturedStdout();

    EXPECT_EQ('x', command);
}

TEST_F(TerminalTest, setDefUsesDefaultCommandForBlankInput)
{
    const std::string command = set_def(std::string_view{" "}, "n");

    EXPECT_EQ('n', command[0]);
    EXPECT_EQ(FINISH_CMD, command[1]);
    EXPECT_TRUE(g_s_default_cmd);
    EXPECT_TRUE(g_univ_default_cmd);
}

TEST_F(TerminalTest, setDefExpandsControlDefaultCommand)
{
    const std::string command = set_def(std::string_view{" "}, "^N");

    EXPECT_EQ(Ctl('N'), command[0]);
    EXPECT_EQ(FINISH_CMD, command[1]);
}

TEST_F(TerminalTest, inCharPrintsPromptDefaultAndReturnsInput)
{
    const std::string prompt{"Continue?"};
    const std::string dflt{"yn"};
    g_pushback.push('y');

    testing::internal::CaptureStdout();
    const std::string command = in_char(prompt, MM_ADD_NEWSGROUP_PROMPT, dflt);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("Continue? [yn] ", output);
    ASSERT_EQ(2, command.size());
    EXPECT_EQ('y', command[0]);
    EXPECT_EQ(FINISH_CMD, command[1]);
}

TEST_F(TerminalTest, inCharCountsPromptNewlinesAndAppliesDefault)
{
    g_term_line = 4;
    g_term_col = 12;
    g_pushback.push(' ');

    testing::internal::CaptureStdout();
    const std::string command = in_char("First\nSecond", MM_ADD_NEWSGROUP_PROMPT, "^N");
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("First\nSecond [^N] ", output);
    ASSERT_EQ(2, command.size());
    EXPECT_EQ(Ctl('N'), command[0]);
    EXPECT_EQ(FINISH_CMD, command[1]);
    EXPECT_EQ(5, g_term_line);
    EXPECT_EQ(0, g_term_col);
}

TEST_F(TerminalTest, inAnswerPrintsPromptAndReturnsCommand)
{
    g_term_line = 4;
    g_term_col = 12;
    const std::string prompt{"Really? "};
    g_pushback.push('\n');
    g_pushback.push('y');

    testing::internal::CaptureStdout();
    const std::string command = in_answer(prompt, MM_FOLLOWUP_NEW_TOPIC_PROMPT);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("Really? y\n", output);
    ASSERT_EQ(1, command.size());
    EXPECT_EQ('y', command[0]);
    EXPECT_EQ(5, g_term_line);
    EXPECT_EQ(0, g_term_col);
}

TEST_F(TerminalTest, printCmdEchoesNormalFinishedCommand)
{
    g_verify = true;
    std::string command{"y"};
    command.push_back(FINISH_CMD);

    testing::internal::CaptureStdout();
    print_cmd(command);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("y\b", output);
}

TEST_F(TerminalTest, printCmdEchoesControlFinishedCommand)
{
    g_verify = true;
    std::string command;
    command.push_back(Ctl('N'));
    command.push_back(FINISH_CMD);

    testing::internal::CaptureStdout();
    print_cmd(command);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("^N\b\b", output);
}

TEST_F(MacroDisplayTest, showMacrosFormatsNestedControlKey)
{
    set_macro("\001A", "result");

    testing::internal::CaptureStdout();
    show_macros();
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ("<so>Macros:<se>\n^AA   result\n", output);
}

TEST_F(MacroDisplayTest, printLinesUsesStringViewExtent)
{
    const std::string text{"alpha\nbeta\nunused"};

    testing::internal::CaptureStdout();
    const int         cmd = print_lines(std::string_view{text.data(), 11}, NO_MARKING);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(0, cmd);
    EXPECT_EQ("alpha\nbeta\n", output);
}

TEST_F(ChoiceInputTest, inChoiceCyclesToNextValue)
{
    g_pushback.push('\n');
    g_pushback.push(' ');

    testing::internal::CaptureStdout();
    std::string       value{"yes"};
    const bool        clean_screen = in_choice("> ", value, "yes/no", MM_OPTION_EDIT_PROMPT);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_TRUE(clean_screen);
    EXPECT_EQ("no", value);
    EXPECT_EQ("<cr><cr><ce><cr>> yes<cr><cr><ce><cr>> no", output);
}

TEST_F(ChoiceInputTest, inChoiceCyclesValueWithinPrefix)
{
    g_pushback.push('\n');
    g_pushback.push(' ');

    testing::internal::CaptureStdout();
    std::string value{"reverse date"};
    const bool  clean_screen =
        in_choice("> ", value, "[reverse] date/subject/author/groups/cnt/points", MM_OPTION_EDIT_PROMPT);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_TRUE(clean_screen);
    EXPECT_EQ("reverse subject", value);
    EXPECT_EQ("<cr><cr><ce><cr>> reverse date<cr><cr><ce><cr>> reverse subject", output);
}

TEST_F(ChoiceInputTest, inChoicePreservesNumericValue)
{
    g_pushback.push('\n');

    testing::internal::CaptureStdout();
    std::string       value{"12"};
    const bool        clean_screen = in_choice("> ", value, "no/<# lines>", MM_OPTION_EDIT_PROMPT);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_TRUE(clean_screen);
    EXPECT_EQ("12", value);
    EXPECT_EQ("<cr><cr><ce><cr>> 12", output);
}

TEST_F(ChoiceInputTest, inChoiceDoesNotSplitSlashInsideFreeFormValue)
{
    g_pushback.push('\n');

    testing::internal::CaptureStdout();
    std::string       value{"a/b"};
    const bool        clean_screen = in_choice("> ", value, "<e.g. a/b>", MM_OPTION_EDIT_PROMPT);
    const std::string output = testing::internal::GetCapturedStdout();

    EXPECT_TRUE(clean_screen);
    EXPECT_EQ("a/b", value);
    EXPECT_EQ("<cr><cr><ce><cr>> a/b", output);
}

TEST_F(ChoiceInputTest, inChoiceEscapeEscapeInterpolatesWholeBuffer)
{
    g_art_search.last_pat = "needle";
    g_art_search.do_read = false;
    g_art_search.how_much = ARTSCOPE_SUBJECT;
    g_pushback.push('\n');
    g_pushback.push('\033');
    g_pushback.push('\033');

    testing::internal::CaptureStdout();
    std::string value{"%/"};
    in_choice("> ", value, "<search>", MM_OPTION_EDIT_PROMPT);
    testing::internal::GetCapturedStdout();

    EXPECT_EQ("/needle/", value);
}

TEST_F(ChoiceInputTest, inChoiceEscapeSlashInsertsSearchPattern)
{
    g_art_search.last_pat = "needle";
    g_art_search.do_read = false;
    g_art_search.how_much = ARTSCOPE_SUBJECT;
    g_pushback.push('\n');
    g_pushback.push('/');
    g_pushback.push('\033');

    testing::internal::CaptureStdout();
    std::string value{"prefix"};
    const bool  clean_screen = in_choice("> ", value, "<search>", MM_OPTION_EDIT_PROMPT);
    testing::internal::GetCapturedStdout();

    EXPECT_TRUE(clean_screen);
    EXPECT_EQ("prefix/needle/", value);
}

TEST_F(MouseBarTest, checkMouseBarPushesClickedButtonCommand)
{
    set_option(OI_UNIV_SEL_BTNS, "[Quit]q");

    testing::internal::CaptureStdout();
    g_mouse.check();
    EXPECT_TRUE(g_mouse.check_bar(3, 75, 23, 0, 75, 23));
    testing::internal::GetCapturedStdout();

    ASSERT_TRUE(macro_pending());
    const char command = read_tty_char();

    EXPECT_EQ('q', command);
}

TEST_F(XMouseInitTest, environmentValueEnablesMouse)
{
    set_env_var("XTERMMOUSE", "y");

    xmouse_init("trn");

    EXPECT_TRUE(g_mouse.use_mouse);
}

TEST_F(XMouseInitTest, environmentValueWinsOverProgramNameSuffix)
{
    set_env_var("XTERMMOUSE", "n");

    xmouse_init("trnx");

    EXPECT_FALSE(g_mouse.use_mouse);
}

TEST_F(XMouseInitTest, programNameSuffixEnablesMouseWhenEnvironmentMissing)
{
    xmouse_init("trnx");

    EXPECT_TRUE(g_mouse.use_mouse);
}

TEST_F(XMouseInitTest, disabledTerminalStateSkipsMouseSetup)
{
    set_env_var("XTERMMOUSE", "y");
    g_can_home = false;

    xmouse_init("trnx");

    EXPECT_FALSE(g_mouse.use_mouse);
}
