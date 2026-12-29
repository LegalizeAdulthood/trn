/* DataSource.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/DataSource.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <config/common.h>
#include <config/env.h>
#include <config/fdio.h>
#include <config/string_case_compare.h>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fmt/format.h>
#include <iterator>
#include <nntp/nntpclient.h>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <trn/ActiveRecordEditor.h>
#include <trn/DataSourceConfig.h>
#include <trn/datasrc.h>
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
#include <utility>
#include <vector>

namespace fs = std::filesystem;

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
#ifndef ANCIENT_NEWS
            ActiveRecordEditor cached{*cached_line, name_len};
            // Safely update the low-water mark
            cached.update_low(active.text);
#endif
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
        std::fseek(fp, 2000000000L, 1);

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

void DataSource::nntp_server_died()
{
    Multirc *mp = g_multirc;
    close();
    m_flags |= DF_UNAVAILABLE;
    unuse_multirc(mp);
    if (!mp->use_multirc())
    {
        g_multirc = nullptr;
    }
    fmt::print(stderr, "\n{}\n", g_nntp.ser_line);
    get_anything();
}

void DataSource::close()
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
        DataSource *save_datasrc = g_data_source;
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
