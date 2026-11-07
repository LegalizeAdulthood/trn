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

bool DataSource::open()
{
    bool success;

    if (m_flags & DF_UNAVAILABLE)
    {
        return false;
    }
    set_data_source(this);
    if (m_flags & DF_OPEN)
    {
        return true;
    }
    if (m_flags & DF_REMOTE)
    {
        if (nntp_connect(m_news_id, true) <= 0)
        {
            m_flags |= DF_UNAVAILABLE;
            return false;
        }
        g_nntp.allow_timeout = false;
        m_nntp_link = g_nntp.link;
        if (m_act_sf.m_refetch_secs)
        {
            constexpr std::string_view control_group_prefix{"control "};
            std::string                active_line;
            active_line.reserve(NNTP_STRLEN);
            switch (nntp_list("active", "control", active_line))
            {
            case 1:
            {
                if (std::string_view{active_line}.substr(0, control_group_prefix.size()) != control_group_prefix)
                {
                    m_act_sf.m_last_fetch = 0;
                    success = active_file_hash(active_line);
                    break;
                }
                std::string next_active_line;
                next_active_line.reserve(LINE_BUF_LEN);
                if (g_nntp.gets(next_active_line, LINE_BUF_LEN) == NGSR_FULL_LINE //
                    && !g_nntp.at_list_end(next_active_line))
                {
                    nntp_finish_list();
                    success = active_file_hash();
                    break;
                }
                // FALL THROUGH
            }

            case 0:
                m_flags |= DF_USE_LIST_ACTIVE;
                if (m_flags & DF_TMP_ACTIVE_FILE)
                {
                    m_flags &= ~DF_TMP_ACTIVE_FILE;
                    m_extra_name.clear();
                    m_act_sf.m_refetch_secs = 0;
                    success = m_act_sf.open({}, "", "");
                }
                else
                {
                    success = active_file_hash();
                }
                break;

            case -2:
                fmt::print("Failed to open news server {}:\n{}\n", m_news_id, g_nntp.ser_line);
                term_down(2);
                success = false;
                break;

            default:
                success = active_file_hash();
                break;
            }
        }
        else
        {
            success = active_file_hash();
        }
    }
    else
    {
        success = active_file_hash();
    }
    if (success)
    {
        m_flags |= DF_OPEN;
        if (m_flags & DF_TRY_OVERVIEW)
        {
            ov_init();
        }
    }
    else
    {
        m_flags |= DF_UNAVAILABLE;
    }
    if (m_flags & DF_REMOTE)
    {
        g_nntp.allow_timeout = true;
    }
    return success;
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

void DataSource::refetch_active(std::time_t now, bool force)
{
    if (!all_bits(m_flags, DF_OPEN | DF_ACTIVE) || !m_act_sf.refetch_due(now, force))
    {
        return;
    }
    if (force && (m_flags & DF_REMOTE))
    {
        m_act_sf.m_last_fetch = 0;
    }
    active_file_hash();
}

void DataSource::remember_active_group(std::string_view group_name, long high, long low, char status)
{
    const std::string new_active_line = fmt::format("{} {:010} {:05} {}\n", group_name, high, low, status);
    (void) m_act_sf.append(new_active_line, static_cast<int>(group_name.size()));
}

void DataSource::finish_new_groups(std::time_t server_time)
{
    m_act_sf.end_append(m_extra_name);
    m_last_new_group = server_time;
}

void DataSource::finish_local_groups(std::time_t last_one, long file_size)
{
    m_last_new_group = last_one + 1;
    m_act_sf.m_recent_cnt = file_size;
}

std::string DataSource::active_file_description() const
{
    std::string active_file;
    active_file.reserve(CMD_BUF_LEN);
    if (m_act_sf.m_fp)
    {
        if (m_flags & DF_TMP_ACTIVE_FILE)
        {
            active_file = "Copy of remote active file";
        }
        else
        {
            fmt::format_to(std::back_inserter(active_file), "Local active file: {}", m_extra_name);
        }
    }
    else
    {
        active_file = "Dynamic active file";
    }
    active_file += m_act_sf.refetch_description();
    active_file += ".\n";
    return active_file;
}

std::string DataSource::group_desc_description() const
{
    std::string group_desc;
    group_desc.reserve(CMD_BUF_LEN);
    if (!m_desc_sf.m_fp && m_desc_sf.m_hp)
    {
        group_desc = "Dynamic group desc. file";
    }
    else if (m_flags & DF_TMP_GROUP_DESC)
    {
        group_desc = "Copy of remote group desc. file";
    }
    else
    {
        fmt::format_to(std::back_inserter(group_desc), "Group desc. file: {}", m_group_desc);
    }
    group_desc += m_desc_sf.refetch_description();
    group_desc += ".\n";
    return group_desc;
}

bool DataSource::active_file_hash(std::string_view first_line)
{
    int ret;
    if (m_flags & DF_REMOTE)
    {
        DataSource *save_datasrc = g_data_source;
        set_data_source(this);
        g_progress.todo = m_act_sf.m_recent_cnt;
        ret = m_act_sf.open(m_extra_name, "active", m_news_id, first_line);
        if (g_progress.count > 0)
        {
            m_act_sf.m_recent_cnt = g_progress.count;
        }
        set_data_source(save_datasrc);
    }
    else
    {
        ret = m_act_sf.open(m_news_id, "", "");
    }
    return ret != 0;
}

std::string DataSource::find_active_group(std::string_view name, ArticleNum high)
{
    ActivePosition    act_pos{};
    std::FILE        *fp = m_act_sf.m_fp;
    std::string      *cached_line{};
    const std::size_t name_len = name.size();

    // Do a quick, hashed lookup

    const SourceFile::Line data = m_act_sf.lookup(name);
    if (data.text)
    {
        cached_line = data.text;
        act_pos = ActivePosition{data.position};
    }
    std::string active_line;
    if (m_flags & DF_USE_LIST_ACTIVE //
        && nntp_flags() & NNTP_NEW_CMD_OK)
    {
        DataSource *save_datasrc = g_data_source;
        set_data_source(this);
        switch (nntp_list("active", name, active_line))
        {
        case 0:
            set_data_source(save_datasrc);
            return {};

        case 1:
            active_line += '\n';
            nntp_finish_list();
            break;

        case -2:
            // TODO
            break;
        }
        set_data_source(save_datasrc);
        if (cached_line == nullptr)
        {
            if (fp && !active_line.empty())
            {
                (void) m_act_sf.append(active_line, static_cast<int>(name_len));
            }
            return active_line;
        }

        if (!active_line.empty())
        {
            ActiveRecordEditor active{active_line, name_len};
# ifndef ANCIENT_NEWS
            ActiveRecordEditor cached{*cached_line, name_len};
            // Safely update the low-water mark
            cached.update_low(active.text);
# endif
            high = active.high();
        }
    }

    if (cached_line != nullptr)
    {
        if ((m_flags & DF_REMOTE) && m_act_sf.m_refetch_secs)
        {
            ActiveRecordEditor cached{*cached_line, name_len};
            if (high && high != cached.high())
            {
                cached.update_high(high);
                std::fseek(fp, act_pos.value_of(), 0);
                fmt::print(fp, "{}", *cached_line);
            }
            return *cached_line;
        }

        // hopefully this forces a reread
        std::fseek(fp,2000000000L,1);

        // if line has changed length or is not there, we should
        // discard/close the active file, and re-open it.
        if (std::fseek(fp, act_pos.value_of(), 0) >= 0)
        {
            std::string file_line;
            file_line.reserve(LINE_BUF_LEN);
            for (int ch = std::fgetc(fp); ch != EOF; ch = std::fgetc(fp))
            {
                file_line += static_cast<char>(ch);
                if (ch == '\n')
                {
                    break;
                }
            }
            if (file_line.size() > name_len && std::string_view{file_line}.substr(0, name_len) == name &&
                file_line[name_len] == ' ')
            {
                // Remember the latest info in our cache.
                *cached_line = file_line;
                return file_line;
            }
        }
        return *cached_line;
    }
    return {}; // no such group
}

std::string DataSource::find_moderator(std::string_view group_name)
{
    if (m_moderators_file == "none")
    {
        return {};
    }
    if (!m_moderators_file.empty() && m_moderators_file != "remote")
    {
        return moderator_address(group_name, file_contents(m_moderators_file));
    }
    if (!(m_flags & DF_REMOTE))
    {
        return {};
    }
    DataSource    *old_source = g_data_source;
    const NNTPLink old_link = g_nntp.link;
    set_data_source(this);
    const auto fetch = []() -> std::string
    {
        if (!g_nntp.link.connection || !g_nntp.link.capabilities.has("LIST", "MODERATORS") ||
            nntp_list("MODERATORS", {}) <= 0 || nntp_response_code(g_nntp.ser_line) != NNTP_LIST_FOLLOWS_VAL)
        {
            return {};
        }
        std::string rules;
        std::string record;
        std::string line;
        for (;;)
        {
            const NNTPGetsResult result = g_nntp.gets(line, NNTP_STRLEN);
            if (result == NGSR_ERROR)
            {
                return {};
            }
            record += line;
            if (result == NGSR_PARTIAL_LINE)
            {
                continue;
            }
            if (g_nntp.at_list_end(record))
            {
                return rules;
            }
            rules += record;
            rules += '\n';
            record.clear();
        }
    };
    const std::string rules = fetch();
    set_data_source(old_source);
    if (old_source == nullptr)
    {
        g_nntp.link = old_link;
    }
    return moderator_address(group_name, rules);
}

std::vector<std::string> DataSource::find_post_moderators(std::string_view group_names)
{
    if (m_act_sf.m_hp == nullptr)
    {
        return {};
    }
    const std::string &file = m_moderators_file;
    const bool         remote_rules = (m_flags & DF_REMOTE) && (file.empty() || file == "remote");
    if (file == "none" ||
        (remote_rules && (!g_nntp.link.connection || !g_nntp.link.capabilities.has("LIST", "MODERATORS"))))
    {
        return {};
    }
    std::istringstream groups{std::string{group_names}};
    if (m_flags & DF_REMOTE)
    {
        g_nntp_art.finish_body(FB_SILENT);
    }
    std::vector<std::string> recipients;
    std::string              group;
    while (std::getline(groups, group, ','))
    {
        const std::size_t first = group.find_first_not_of(" \t\r");
        if (first == std::string::npos)
        {
            continue;
        }
        group = group.substr(first, group.find_last_not_of(" \t\r") - first + 1);
        std::istringstream active{find_active_group(group, ArticleNum{})};
        std::string        name;
        std::string        high;
        std::string        low;
        std::string        flag;
        if (!(active >> name >> high >> low >> flag) || name != group || flag != "m")
        {
            continue;
        }
        std::string address = find_moderator(group);
        if (!address.empty())
        {
            const auto position = std::lower_bound(recipients.begin(), recipients.end(), address);
            if (position == recipients.end() || *position != address)
            {
                recipients.insert(position, std::move(address));
            }
        }
    }
    return recipients;
}

void DataSource::prepare_group_descriptions(DescriptionLookup lookup)
{
    if (m_desc_sf.m_hp)
    {
        return;
    }
    find_group_desc("control");
    if (m_desc_sf.m_fp)
    {
        if (lookup == DescriptionLookup::CACHED_ONLY)
        {
            m_flags |= DF_NO_XGTITLE; // TODO: ok?
        }
    }
    else
    {
        m_desc_sf.m_refetch_secs = 0;
    }
}

std::string_view DataSource::find_group_desc(std::string_view group_name)
{
    const int grouplen = static_cast<int>(group_name.size());

    if (m_group_desc.empty())
    {
        return {};
    }

    if (!m_desc_sf.m_hp)
    {
        int ret;
        if ((m_flags & DF_REMOTE) && m_desc_sf.m_refetch_secs)
        {
            set_data_source(this);
            if ((m_flags & (DF_TMP_GROUP_DESC | DF_NO_XGTITLE)) == DF_TMP_GROUP_DESC //
                && g_net_speed < 5)
            {
                (void) m_desc_sf.open({}, "", "");
                goto try_group_description;
            }
            g_progress.todo = m_desc_sf.m_recent_cnt;
            ret = m_desc_sf.open(m_group_desc, "newsgroups", m_news_id);
            if (g_progress.count > 0)
            {
                m_desc_sf.m_recent_cnt = g_progress.count;
            }
        }
        else
        {
            ret = m_desc_sf.open(m_group_desc, "", "");
        }
        if (!ret)
        {
            if (m_flags & DF_TMP_GROUP_DESC)
            {
                m_flags &= ~DF_TMP_GROUP_DESC;
                std::error_code error;
                fs::remove(m_group_desc, error);
            }
            m_group_desc.clear();
            return {};
        }
        if (ret == 2 || !m_desc_sf.m_refetch_secs)
        {
            m_flags |= DF_NO_XGTITLE;
        }
    }

    if (const SourceFile::Line data = m_desc_sf.lookup(group_name); data.text)
    {
        return std::string_view{*data.text}.substr(grouplen + 1);
    }

try_group_description:
    if ((m_flags & (DF_REMOTE | DF_NO_XGTITLE)) == DF_REMOTE)
    {
        set_data_source(this);
        if (nntp_group_description(group_name) > 0)
        {
            std::string description_line;
            description_line.reserve(NNTP_STRLEN);
            if (g_nntp.gets(description_line, NNTP_STRLEN - 1) == NGSR_ERROR)
            {
                description_line = g_nntp.ser_line;
            }
            if (g_nntp.at_list_end(description_line))
            {
                return m_desc_sf.append(fmt::format("{} \n", group_name), grouplen).substr(grouplen + 1);
            }
            description_line += '\n';
            nntp_finish_list();
            return m_desc_sf.append(description_line, grouplen).substr(grouplen + 1);
        }
        m_flags |= DF_NO_XGTITLE;
        if (m_desc_sf.m_lines.empty())
        {
            m_desc_sf.close();
            if (m_flags & DF_TMP_GROUP_DESC)
            {
                return find_group_desc(group_name);
            }
            m_group_desc.clear();
        }
    }
    return {};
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
