/* trn/MouseInteraction.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_MOUSE_INTERACTION_H
#define TRN_MOUSE_INTERACTION_H

#include <string>
#include <vector>

struct MouseButton
{
    std::string label;
    std::string command;
    bool        has_label{};
};

using MouseButtonList = std::vector<MouseButton>;

struct MouseInteraction
{
    void off();
    void check();
    void draw_bar(int limit, bool restore_cursor);
    bool check_bar(int btn, int x, int y, int btn_clk, int x_clk, int y_clk);

    // TODO: private
    void on();
    void input(const char *cp);

    bool                   use_mouse{};
    std::string            modes{"acjlptwvK"};
    int                    bar_cnt{};
    int                    bar_width{};
    bool                   is_down{};
    const MouseButtonList *bar_btns{};
    int                    bar_start{};
    bool                   is_on{};
    int                    last_btn{};
    int                    last_x{};
    int                    last_y{};
    double                 last_time{};
};

#endif
