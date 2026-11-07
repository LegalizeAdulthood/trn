/* datasrc.cpp
 * vi: set sw=4 ts=8 ai sm noet :
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/datasrc.h>

#include <config/common.h>
#include <config/env.h>
#include <config/fdio.h>
#include <config/string_case_compare.h>
#include <nntp/nntpclient.h>
#include <trn/ActiveRecordEditor.h>
#include <trn/DataSourceConfig.h>
#include <trn/edit_dist.h>
#include <trn/file-contents.h>
#include <trn/hash.h>
#include <trn/IniDocument.h>
#include <trn/IniSectionValues.h>
#include <trn/moderators.h>
#include <trn/ngdata.h>
#include <trn/nntp.h>
#include <trn/rcstuff.h>
#include <trn/rt-ov.h>
#include <trn/rt-util.h>
#include <trn/smisc.h>
#include <trn/string-algos.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/univ.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>

#include <fmt/format.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

std::vector<DataSource> g_data_sources;                           // all data sources
DataSource             *g_data_source{};                          // the current data source
std::string             g_trn_access_text;                        //
std::string             g_nntp_auth_file;                         //
time_t                  g_def_refetch_secs{DEFAULT_REFETCH_SECS}; // -z

static std::string                dir_or_empty(DataSource *dp, std::string_view dir, DataSourceFlags flag);
static std::string                file_or_empty(std::string_view fn);
static void                       check_distance(std::string_view candidate_name,
                                                 std::vector<std::string> &newsgroup_matches, int &best_match);
static int                        get_near_miss(const std::vector<std::string> &newsgroup_matches);
static DataSource                *new_data_source(std::string_view name, const DataSourceConfig &config);
static std::string                read_data_sources(std::string_view filename);

/// @brief Initializes the data sources for the application.
///
/// This function sets up the global data source list, reads configuration
/// values, and creates default data sources based on the environment and
/// configuration files. It ensures that the data sources are prepared for
/// use by other parts of the application.
///
/// Global variables initialized:
/// - `g_data_sources`: The global list of data sources.
/// - `g_nntp_auth_file`: The NNTP authentication file path.
/// - `g_trn_access_text`: TRN access configuration text.
///
void data_source_init()
{
    std::string_view active_file;

    g_data_sources.clear();
    g_data_sources.reserve(20);

    g_nntp_auth_file = file_exp(NNTP_AUTH_FILE);

    std::string       server_name = get_env_var("NNTPSERVER");
    const std::string force_auth = get_env_var("NNTP_FORCE_AUTH");
    if (!server_name.empty() && server_name != "local")
    {
        DataSourceConfig      config;
        const AuthCredentials credentials = read_auth_file(g_nntp_auth_file);
        config.set_nntp_server(server_name);
        config.set_auth_user(credentials.user);
        config.set_auth_password(credentials.password);
        config.set_force_auth(force_auth);
        new_data_source("default", config);
    }

    g_trn_access_text = read_data_sources(TRNACCESS);
    std::string default_access_text = read_data_sources(DEFACCESS);
    if (g_trn_access_text.empty())
    {
        g_trn_access_text = std::move(default_access_text);
    }

    if (server_name.empty())
    {
        server_name = file_exp(SERVER_NAME);
        if (!server_name.empty())
        {
            if (file_ref(server_name))
            {
                server_name = nntp_server_name(server_name);
            }
        }
        if (server_name == "local")
        {
            server_name.clear();
            active_file = ACTIVE;
        }
        DataSourceConfig config;
        if (!server_name.empty())
        {
            config.set_nntp_server(server_name);
        }
        if (!active_file.empty())
        {
            config.set_active_file(active_file);
        }
        config.set_spool_dir(NEWS_SPOOL);
        config.set_overview_dir(OVERVIEW_DIR);
        config.set_overview_format_file(OVERVIEW_FMT);
        config.set_active_times(ACTIVE_TIMES);
        config.set_group_desc(GROUP_DESC);
        if (!server_name.empty())
        {
            const AuthCredentials credentials = read_auth_file(g_nntp_auth_file);
            config.set_auth_user(credentials.user);
            config.set_auth_password(credentials.password);
            config.set_force_auth(force_auth);
        }
        new_data_source("default", config);
    }
}

void data_source_finalize()
{
    if (!g_data_sources.empty())
    {
        for (DataSource &data_source : g_data_sources)
        {
            data_source.close();
        }

        g_data_sources.clear();
    }
    g_data_source = nullptr;
    g_trn_access_text.clear();
    g_nntp_auth_file.clear();
}

/// @brief Reads data sources from the specified file.
///
/// This function reads and parses data sources from an INI-style file. It
/// processes each section and conditionally creates new data sources based
/// on the parsed values.
///
/// @param filename The name of the file to read data sources from.
/// @return The file contents, or an empty string if the file could not be
///         opened or read.
///
static std::string read_data_sources(std::string_view filename)
{
    IniSectionValues values;
    std::string      contents = file_contents(file_exp(filename));

    if (contents.empty())
    {
        return {};
    }

    IniDocument document{contents, filename};
    for (const IniSection section : document)
    {
        if (section.has_condition())
        {
            if (!check_ini_cond(section.condition()))
            {
                continue;
            }
        }

        const std::string_view section_name = section.name();
        if (string_case_equal(section_name.substr(0, 6), "group "))
        {
            continue;
        }
        parse_ini_section(section, DataSourceConfig::schema(), values);
        new_data_source(section_name, DataSourceConfig::from(values));
    }
    return contents;
}

DataSource *get_data_source(std::string_view name)
{
    for (DataSource *dp = data_source_first(); dp; dp = data_source_next(dp))
    {
        if (dp->m_name == name)
        {
            return dp;
        }
    }
    return nullptr;
}

static DataSource *new_data_source(std::string_view name, const DataSourceConfig &config)
{
    const std::optional<std::string_view> nntp_server = config.nntp_server();
    const std::optional<std::string_view> active_file = config.active_file();

    if (!nntp_server && !active_file)
    {
        return nullptr;
    }

    DataSource *dp = &g_data_sources.emplace_back();

    if (nntp_server)
    {
        dp->m_flags |= DF_REMOTE;
    }

    dp->m_name.assign(name);
    if (dp->m_name == "default")
    {
        dp->m_flags |= DF_DEFAULT;
    }

    if (nntp_server)
    {
        dp->m_news_id = *nntp_server;
        const std::string::size_type port_separator = dp->m_news_id.find(';');
        if (port_separator != std::string::npos)
        {
            const std::string_view port_text{dp->m_news_id.data() + port_separator + 1,
                                             dp->m_news_id.size() - port_separator - 1};
            (void) std::from_chars(port_text.data(), port_text.data() + port_text.size(), dp->m_nntp_link.port_number);
            dp->m_news_id.resize(port_separator);
        }

        const std::optional<std::string_view> active_file_refetch = config.active_file_refetch();
        if (active_file_refetch && !active_file_refetch->empty())
        {
            dp->m_act_sf.m_refetch_secs = text_to_secs(*active_file_refetch, g_def_refetch_secs);
        }
        else if (!active_file)
        {
            dp->m_act_sf.m_refetch_secs = g_def_refetch_secs;
        }
    }
    else
    {
        dp->m_news_id = file_exp(*active_file);
    }

    if (std::string spool_dir = file_or_empty(config.spool_dir().value_or(std::string_view{})); !spool_dir.empty())
    {
        dp->m_spool_dir = spool_dir;
    }
    else
    {
        dp->m_spool_dir = g_tmp_dir;
    }

    dp->m_over_dir = dir_or_empty(dp, config.overview_dir().value_or(std::string_view{}), DF_TRY_OVERVIEW);
    dp->m_over_fmt = file_or_empty(config.overview_format_file().value_or(std::string_view{}));
    const std::string_view moderators = config.moderators_file().value_or(std::string_view{});
    if (!moderators.empty())
    {
        dp->m_moderators_file =
            moderators == "none" || moderators == "remote" ? std::string{moderators} : file_exp(moderators);
    }
    else if (!(dp->m_flags & DF_REMOTE))
    {
        dp->m_moderators_file = (fs::path{dp->m_news_id}.parent_path() / "moderators").generic_string();
    }
    dp->m_group_desc = dir_or_empty(dp, config.group_desc().value_or(std::string_view{}), DF_NONE);
    dp->m_extra_name = dir_or_empty(dp, config.active_times().value_or(std::string_view{}), DF_ADD_OK);
    if (dp->m_flags & DF_REMOTE)
    {
        // FYI, we know extra_name is empty in this case.
        if (active_file)
        {
            dp->m_extra_name = file_exp(*active_file);
            stat_t extra_stat{};
            if (stat(dp->m_extra_name.c_str(), &extra_stat) >= 0)
            {
                dp->m_act_sf.m_last_fetch = extra_stat.st_mtime;
            }
        }
        else
        {
            dp->m_extra_name = temp_filename();
            dp->m_flags |= DF_TMP_ACTIVE_FILE;
            if (!dp->m_act_sf.m_refetch_secs)
            {
                dp->m_act_sf.m_refetch_secs = 1;
            }
        }

        const std::optional<std::string_view> group_desc_refetch = config.group_desc_refetch();
        if (group_desc_refetch && !group_desc_refetch->empty())
        {
            dp->m_desc_sf.m_refetch_secs = text_to_secs(*group_desc_refetch, g_def_refetch_secs);
        }
        else if (dp->m_group_desc.empty())
        {
            dp->m_desc_sf.m_refetch_secs = g_def_refetch_secs;
        }
        if (!dp->m_group_desc.empty())
        {
            stat_t desc_stat{};
            if (stat(dp->m_group_desc.c_str(), &desc_stat) >= 0)
            {
                dp->m_desc_sf.m_last_fetch = desc_stat.st_mtime;
            }
        }
        else
        {
            dp->m_group_desc = temp_filename();
            dp->m_flags |= DF_TMP_GROUP_DESC;
            if (!dp->m_desc_sf.m_refetch_secs)
            {
                dp->m_desc_sf.m_refetch_secs = 1;
            }
        }
    }
    const auto yes = [](std::optional<std::string_view> value, bool default_value)
    { return value && !value->empty() ? value->front() == 'y' || value->front() == 'Y' : default_value; };
    dp->m_nntp_link.allow_starttls = yes(config.starttls(), true);
    dp->m_nntp_link.allow_legacy_auth = yes(config.allow_legacy_auth(), true);
    dp->m_nntp_link.implicit_tls = yes(config.implicit_tls(), false);
    dp->m_nntp_link.require_tls_for_auth = yes(config.require_tls_for_auth(), false);
    dp->m_nntp_link.require_tls_for_posting = yes(config.require_tls_for_posting(), false);
    if (const std::optional<std::string_view> force_auth = config.force_auth();
        force_auth && !force_auth->empty() && (force_auth->front() == 'y' || force_auth->front() == 'Y'))
    {
        dp->m_nntp_link.flags |= NNTP_FORCE_AUTH_NEEDED;
    }
    if (const std::optional<std::string_view> auth_user = config.auth_user(); auth_user && !auth_user->empty())
    {
        dp->m_auth_user = *auth_user;
    }
    if (const std::optional<std::string_view> auth_password = config.auth_password();
        auth_password && !auth_password->empty())
    {
        dp->m_auth_pass = *auth_password;
    }
    if (const std::optional<std::string_view> xhdr_broken = config.xhdr_broken();
        xhdr_broken && !xhdr_broken->empty() && (xhdr_broken->front() == 'y' || xhdr_broken->front() == 'Y'))
    {
        dp->m_flags |= DF_XHDR_BROKEN;
    }
    if (const std::optional<std::string_view> xrefs = config.xrefs();
        xrefs && !xrefs->empty() && (xrefs->front() == 'n' || xrefs->front() == 'N'))
    {
        dp->m_flags |= DF_NO_XREFS;
    }

    return dp;
}

static std::string dir_or_empty(DataSource *dp, std::string_view dir, DataSourceFlags flag)
{
    if (dir.empty() || dir == "remote")
    {
        dp->m_flags |= flag;
        if (dp->m_flags & DF_REMOTE)
        {
            return {};
        }
        if (flag == DF_ADD_OK)
        {
            return dp->m_news_id + ".times";
        }
        if (flag == DF_NONE)
        {
            const std::size_t slash = dp->m_news_id.rfind('/');
            if (slash == std::string::npos)
            {
                return {};
            }
            return dp->m_news_id.substr(0, slash + 1) + "newsgroups";
        }
        return dp->m_spool_dir;
    }

    if (dir == "none")
    {
        return {};
    }

    dp->m_flags |= flag;
    const std::string expanded_dir = file_exp(dir);
    if (expanded_dir == dp->m_spool_dir)
    {
        return dp->m_spool_dir;
    }
    return expanded_dir;
}

static std::string file_or_empty(std::string_view file)
{
    if (file.empty() || file == "none" || file == "remote")
    {
        return {};
    }
    return file_exp(file);
}

void set_data_source(DataSource *dp)
{
    if (g_data_source)
    {
        g_data_source->m_nntp_link = g_nntp.link;
    }
    if (dp)
    {
        g_nntp.link = dp->m_nntp_link;
    }
    g_data_source = dp;
}

void check_data_sources()
{
    std::time_t now = std::time(nullptr);

    if (!g_data_sources.empty())
    {
        for (DataSource *dp = data_source_first(); dp; dp = data_source_next(dp))
        {
            if ((dp->m_flags & DF_OPEN) && dp->m_nntp_link.connection)
            {
                std::time_t limit = ((dp->m_flags & DF_ACTIVE) ? 30 * 60 : 10 * 60);
                if (now - dp->m_nntp_link.last_command > limit)
                {
                    DataSource *save_datasrc = g_data_source;
                    set_data_source(dp);
                    g_nntp.close(true);
                    dp->m_nntp_link = g_nntp.link;
                    set_data_source(save_datasrc);
                }
            }
        }
    }
}

void DataSource ::close()
{
    if (m_flags & DF_REMOTE)
    {
        if (m_flags & DF_TMP_ACTIVE_FILE)
        {
            std::error_code error;
            fs::remove(m_extra_name, error);
        }
        else
        {
            m_act_sf.end_append(m_extra_name);
        }
        if (!m_group_desc.empty())
        {
            if (m_flags & DF_TMP_GROUP_DESC)
            {
                std::error_code error;
                fs::remove(m_group_desc, error);
            }
            else
            {
                m_desc_sf.end_append(m_group_desc);
            }
        }
    }

    if (!(m_flags & DF_OPEN))
    {
        return;
    }

    if (m_flags & DF_REMOTE)
    {
        DataSource* save_datasrc = g_data_source;
        set_data_source(this);
        g_nntp.close(true);
        m_nntp_link = g_nntp.link;
        set_data_source(save_datasrc);
    }
    m_act_sf.close();
    m_desc_sf.close();
    m_flags &= ~DF_OPEN;
    if (g_data_source == this)
    {
        g_data_source = nullptr;
    }
}

// Edit Distance extension to trn
//
//      Mark Maimone (mwm@cmu.edu)
//      Carnegie Mellon Computer Science
//      9 May 1993
//
//      This code helps trn handle typos in newsgroup names much more
//   gracefully.  Instead of "... does not exist!!", it will pick the
//   nearest one, or offer you a choice if there are several options.
//

// find_close_match -- Finds the closest match for the string given in
// global g_newsgroup_name.  If found, the result will be the corrected string
// returned in that global.
//
// We compare the (presumably misspelled) newsgroup name with all legal
// newsgroups, using the Edit Distance metric.  The edit distance between
// two strings is the minimum number of simple operations required to
// convert one string to another (the implementation here supports INSERT,
// DELETE, CHANGE and SWAP).  This gives every legal newsgroup an integer
// rank.
//
// You might want to present all of the closest matches, and let the user
// choose among them.  But because I'm lazy I chose to only keep track of
// all newsgroups with the single smallest error.
// A more flexible approach would keep around the 10 best matches, whether
// or not they had precisely the same edit distance, but oh well.
//

int find_close_match()
{
    int                      ret = 0;
    int                      best_match = -1;
    std::vector<std::string> newsgroup_matches;
    newsgroup_matches.reserve(MAX_NG);

    // Iterate over all legal newsgroups
    for (DataSource *dp = data_source_first(); dp; dp = data_source_next(dp))
    {
        if (dp->m_flags & DF_OPEN)
        {
            if (!dp->visit_cached_active_groups(
                    [&newsgroup_matches, &best_match](std::string_view line)
                    {
                        const std::string_view::const_iterator key_end =
                            std::find_if(line.begin(), line.end(),
                                         [](char ch) { return std::isspace(static_cast<unsigned char>(ch)); });
                        check_distance(line.substr(0, static_cast<std::size_t>(key_end - line.begin())),
                                       newsgroup_matches, best_match);
                    }))
            {
                ret = -1;
            }
        }
    }

    if (ret < 0)
    {
        for (const NewsgroupData *newsgroup : g_ng_order.order)
        {
            if (newsgroup->m_num_offset != 0 && newsgroup->m_to_read != TR_IGNORE)
            {
                check_distance(newsgroup->rc_name(), newsgroup_matches, best_match);
            }
        }
        ret = 0;
    }

    // If there's just one possibility, go with it.

    switch (newsgroup_matches.size())
    {
    case 0:
        break;
    case 1:
    {
        const std::string &match = newsgroup_matches.front();
        if (g_verbose)
        {
            fmt::print("(I assume you meant {})\n", match);
        }
        else
        {
            fmt::print("(Using {})\n", match);
        }
        set_newsgroup_name(match);
        ret = 1;
        break;
    }

    default:
        ret = get_near_miss(newsgroup_matches);
        break;
    }
    return ret;
}

static void check_distance(std::string_view candidate_name, std::vector<std::string> &newsgroup_matches,
                           int &best_match)
{
    // Efficiency: don't call edit_dist when the lengths are too different.
    const int ngname_len = static_cast<int>(g_newsgroup_name.length());
    const int candidate_len = static_cast<int>(candidate_name.size());
    if (candidate_len < ngname_len)
    {
        if (ngname_len - candidate_len > LENGTH_HACK)
        {
            return;
        }
    }
    else
    {
        if (candidate_len - ngname_len > LENGTH_HACK)
        {
            return;
        }
    }

    const std::string_view newsgroup_name{g_newsgroup_name};
    int                    value = edit_distn(newsgroup_name, candidate_name);
    if (value > MIN_DIST)
    {
        return;
    }

    if (value < best_match)
    {
        newsgroup_matches.clear();
    }
    if (best_match < 0 || value <= best_match)
    {
        if (std::find_if(newsgroup_matches.begin(), newsgroup_matches.end(), [candidate_name](const std::string &match)
                         { return std::string_view{match} == candidate_name; }) != newsgroup_matches.end())
        {
            return;
        }
        best_match = value;
        if (newsgroup_matches.size() < static_cast<std::size_t>(MAX_NG))
        {
            newsgroup_matches.emplace_back(candidate_name);
        }
    }
}

// Now we've got several potential matches, and have to choose between them
// somehow.  Again, results will be returned in global g_newsgroup_name.
//
static int get_near_miss(const std::vector<std::string> &newsgroup_matches)
{
    std::string options;

    if (g_verbose)
    {
        fmt::print("However, here are some close matches:\n");
    }
    for (std::size_t i = 0; i < newsgroup_matches.size(); i++)
    {
        fmt::print("  {}.  {}\n", i + 1, newsgroup_matches[i]);
        options += std::to_string(i + 1);
    }
    options += 'n';

    const std::string prompt{g_verbose ? "Which of these would you like?" : "Which?"};
    while (true)
    {
        MinorMode   mode_save = g_mode;
        GeneralMode gmode_save = g_general_mode;
        const int   newlines = static_cast<int>(std::count(prompt.begin(), prompt.end(), '\n'));
        std::string command;
        char        command_char{};

        while (true)
        {
            unflush_output();
            fmt::print("{} [{}] ", prompt, options);
            std::fflush(stdout);
            term_down(newlines);
            eat_typeahead();
            set_mode(GM_PROMPT, MM_ADD_NEWSGROUP_PROMPT);
            command = get_cmd();
            command_char = command.empty() ? '\0' : command.front();
            if (!errno && command_char != '\f')
            {
                break;
            }
            newline();
        }
        g_s_default_cmd = false;
        g_univ_default_cmd = false;
        bool use_default = command_char == ' ';
#ifndef STRICT_CR
        use_default = use_default || command_char == '\n' || command_char == '\r';
#endif
        if (use_default)
        {
            g_s_default_cmd = true;
            g_univ_default_cmd = true;
            command.clear();
            command.push_back(options.empty() ? '\0' : options.front());
            command.push_back(FINISH_CMD);
            command_char = command.front();
        }
        set_mode(gmode_save, mode_save);
        if (g_verify && command.size() > 1 && command[1] == FINISH_CMD)
        {
            if (!at_norm_char(std::string_view{&command_char, 1}))
            {
                std::putchar('^');
                std::putchar((command_char & 0x7F) | 64);
                backspace();
                backspace();
            }
            else
            {
                std::putchar(command_char);
                backspace();
            }
            std::fflush(stdout);
        }

        std::putchar('\n');
        switch (command_char)
        {
        case 'n':
        case 'N':
        case 'q':
        case 'Q':
        case 'x':
        case 'X':
            return 0;

        case 'h':
        case 'H':
            if (g_verbose)
            {
                fmt::print("  You entered an illegal newsgroup name, and these are the nearest possible\n"
                           "  matches.  If you want one of these, then enter its number.  Otherwise\n"
                           "  just say 'n'.\n");
            }
            else
            {
                fmt::print("Illegal newsgroup, enter a number or 'n'.\n");
            }
            continue;

        default:
            if (std::isdigit(static_cast<unsigned char>(command_char)))
            {
                const std::size_t pos = options.find(command_char);
                if (pos < newsgroup_matches.size())
                {
                    set_newsgroup_name(newsgroup_matches[pos]);
                    return 1;
                }
            }
            fmt::print("Type h for help.\n");
            break;
        }

        settle_down();
    }
}
