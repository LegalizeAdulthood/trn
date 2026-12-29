// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#pragma once

// Construct and release guards on the application thread.
class SigIntHolder
{
public:
    SigIntHolder();
    ~SigIntHolder()
    {
        release();
    }

    SigIntHolder(const SigIntHolder &) = delete;
    SigIntHolder &operator=(const SigIntHolder &) = delete;

    void release() noexcept;

private:
    bool m_active{};
};
