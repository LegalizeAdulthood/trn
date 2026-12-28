/* env.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <util/env-internal.h>

#include <config/common.h>
#include <config/get_user_info.h>
#include <config/pipe_io.h>
#include <trn/init.h>
#include <trn/util.h>
#include <util/util2.h>

#include <fmt/format.h>

#ifdef HAS_RES_INIT
#include <arpa/nameser.h>
#include <netinet/in.h>
#include <resolv.h>
#endif

#ifdef WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <winsock2.h>
#endif

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

std::string g_home_dir;      // login directory
std::string g_dot_dir;       // where . files go
std::string g_trn_dir;       // usually %./.trn
std::string g_lib;           // news library
std::string g_rn_lib;        // private news program library
std::string g_tmp_dir;       // where tmp files go
std::string g_login_name;    // login name of user
std::string g_real_name;     // real name of user
std::string g_p_host_name;   // host name in a posting
std::string g_local_host;    // local host name
int         g_net_speed{20}; // how fast our net-connection is

static std::function<EnvironmentLookup> s_getenv_fn = std::getenv;

static std::string get_environment_value(const char *name, std::string_view default_value = {})
{
    const char *value = s_getenv_fn(name);
    return value == nullptr || *value == '\0' ? std::string{default_value} : std::string{value};
}

static void env_init2();
static bool set_user_name();
static bool set_p_host_name();

void set_environment(std::function<EnvironmentLookup> getenv_fn)
{
    if (getenv_fn)
    {
        s_getenv_fn = std::move(getenv_fn);
    }
    else
    {
        s_getenv_fn = std::getenv;
    }
}

bool env_init(bool lax, const std::function<bool()> &set_user_name_fn, const std::function<bool()> &set_host_name_fn)
{
    bool fully_successful = true;

    const char *val = s_getenv_fn("TMPDIR");
    if (val == nullptr)
    {
        g_tmp_dir = get_environment_value("TMP", "/tmp");
    }
    else
    {
        g_tmp_dir = val;
    }

    resolve_startup_account(lax, g_login_name, g_home_dir, s_getenv_fn);

    if (!set_user_name_fn())
    {
        g_login_name.clear();
        g_real_name.clear();
        fully_successful = false;
    }
    env_init2();

    // set g_p_host_name to the hostname of our local machine
    if (!set_host_name_fn())
    {
        fully_successful = false;
    }

    {
        const std::string net_speed = get_environment_value("NETSPEED", "5");
        if (net_speed.front() == 'f')
        {
            g_net_speed = 10;
        }
        else if (net_speed.front() == 's')
        {
            g_net_speed = 1;
        }
        else
        {
            int parsed_net_speed{};
            (void) std::from_chars(net_speed.data(), net_speed.data() + net_speed.size(), parsed_net_speed);
            g_net_speed = parsed_net_speed;
            g_net_speed = std::max(g_net_speed, 1);
        }
    }

    return fully_successful;
}

bool env_init(bool lax)
{
    return env_init(lax, set_user_name, set_p_host_name);
}

void env_final()
{
    g_p_host_name.clear();
    g_local_host.clear();
    g_real_name.clear();
    g_login_name.clear();
    g_home_dir.clear();
    g_tmp_dir.clear();
    g_dot_dir.clear();
    g_trn_dir.clear();
    g_lib.clear();
    g_rn_lib.clear();
}

static void env_init2()
{
    if (!g_dot_dir.empty()) // Avoid running multiple times.
    {
        return;
    }

    if (g_home_dir.empty())
    {
        g_home_dir = "/";
    }
    g_dot_dir = get_environment_value("DOTDIR", g_home_dir);
    g_trn_dir = file_exp(get_environment_value("TRNDIR", TRNDIR));
    g_lib = file_exp(NEWS_LIB);
    g_rn_lib = file_exp(PRIVATE_LIB);
}

static bool set_user_name()
{
    UserInfo info = get_startup_user_info(g_login_name);
    if (info.login.empty())
    {
        return false;
    }
    if (g_home_dir.empty())
    {
        try
        {
            g_home_dir = info.home.string();
        }
        catch (const std::system_error &)
        {
            // Leave the home directory unset so env_init2 can supply its default.
        }
    }

    env_init2(); // Resolve the startup directories before opening the name file.
    if (std::ifstream input{file_exp(FULLNAMEFILE)}; !std::getline(input, g_real_name) || g_real_name.empty())
    {
        g_real_name = std::move(info.real_name);
    }
    return true;
}

static bool set_p_host_name()
{
    bool        hostname_ok = true;
    std::string local_host_name;

    // Find the local hostname

#ifdef HAS_GETHOSTNAME
#ifdef WIN32
    const WORD version = MAKEWORD(2, 2);
    WSADATA    data;
    WSAStartup(version, &data);
#endif
    std::string host_buffer(TCBUF_SIZE + 1, '\0');
    gethostname(host_buffer.data(), TCBUF_SIZE);
    host_buffer.resize(host_buffer.find('\0'));
    local_host_name = host_buffer;
#else
# ifdef HAS_UNAME
    // get sysname
    uname(&utsn);
    local_host_name = utsn.nodename;
# else
#  ifdef PIPE_HOST_CMD
    {
        std::FILE *pipefp = popen(PIPE_HOST_CMD, "r");

        if (pipefp == nullptr)
        {
            fmt::print("Can't find hostname\n");
            finalize(1);
        }
        for (int ch = std::fgetc(pipefp); ch != EOF && ch != '\n'; ch = std::fgetc(pipefp))
        {
            local_host_name += static_cast<char>(ch);
        }
        pclose(pipefp);
    }
#  else
    local_host_name = "!INVALID!";
#  endif // PIPE_HOST_CMD
# endif // HAS_UNAME
#endif // HAS_GETHOSTNAME
    g_local_host = local_host_name;

    // Build the host name that goes in postings

    std::string posting_host_name;
    std::string_view filename{POSTING_HOSTNAME};
    if (file_ref(filename) || filename[0] == '~')
    {
        std::ifstream input{file_exp(filename)};
        if (!input)
        {
            posting_host_name = ".";
        }
        else
        {
            posting_host_name = g_local_host;
            std::string posting_host_buffer;
            posting_host_buffer.reserve(TCBUF_SIZE);
            if (std::getline(input, posting_host_buffer))
            {
                posting_host_name = posting_host_buffer;
            }
        }
    }
    else
    {
        posting_host_name = POSTING_HOSTNAME;
    }

    if (!posting_host_name.empty() && posting_host_name.front() == '.')
    {
        posting_host_name = g_local_host + (posting_host_name.size() > 1 ? posting_host_name : "");
    }

    if (posting_host_name.find('.') == std::string::npos)
    {
        if (!posting_host_name.empty())
        {
            posting_host_name += ".";
        }
#ifdef HAS_RES_INIT
        if (!(_res.options & RES_INIT))
        {
            res_init();
        }
        if (_res.defdname != nullptr)
        {
            posting_host_name += _res.defdname;
        }
        else
#endif
#ifdef HAS_GETDOMAINNAME
        {
            std::string      domain_name(LINE_BUF_LEN + 1, '\0');
            std::string_view domain_name_text;
            if (getdomainname(domain_name.data(), LINE_BUF_LEN) == 0)
            {
                domain_name.resize(domain_name.find('\0'));
                domain_name_text = domain_name;
            }
            if (!domain_name_text.empty() && domain_name_text != "(none)")
            {
                posting_host_name += domain_name_text;
            }
            else
#endif
            {
                posting_host_name += "UNKNOWN.HOST";
                hostname_ok = false;
            }
#ifdef HAS_GETDOMAINNAME
        }
#endif
    }
    g_p_host_name = posting_host_name;
    return hostname_ok;
}
