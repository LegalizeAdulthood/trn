/* nntp/INNTPConnection.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_I_NNTP_CONNECTION_H
#define TRN_I_NNTP_CONNECTION_H

#include <boost/system/error_code.hpp>

#include <functional>
#include <memory>
#include <stdlib.h> // size_t
#include <string>
#include <string_view>

using error_code_t = boost::system::error_code;

struct INNTPConnection
{
    virtual ~INNTPConnection();

    virtual std::string read_line(error_code_t &ec) = 0;
    virtual void        write_line(const std::string &line, error_code_t &ec) = 0;
    virtual void        write(std::string_view buffer, error_code_t &ec) = 0;
    virtual size_t      read(char *buf, size_t size, error_code_t &ec) = 0;
    virtual void        start_tls(error_code_t &ec) = 0;
};

// use a shared_ptr to allow copying of NNTPLink structure like a value.
using ConnectionPtr = std::shared_ptr<INNTPConnection>;

using ConnectionFactory = std::function<ConnectionPtr(std::string_view machine, int port, std::string_view service)>;

#endif
