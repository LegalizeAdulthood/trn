// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#pragma once

enum class TerminalInputStatus
{
    NOT_READY,
    READY,
    BYTE_READ
};

class TerminalInputPoll
{
public:
    bool initialize();
    // BYTE_READ means the poll consumed a byte that the caller must preserve.
    TerminalInputStatus poll(char &byte) const;

private:
    int m_fd{};
};

int read_terminal_input(char *buffer, int size);
