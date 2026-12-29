/* SourceFile.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/SourceFile.h>

#include <config/common.h>
#include <nntp/nntpclient.h>
#include <trn/hash.h>
#include <trn/nntp.h>
#include <trn/rt-util.h>
#include <trn/terminal.h>
#include <trn/utf.h>
#include <trn/util.h>
#include <util/env.h>

#include <fmt/format.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <filesystem>
#include <memory>
#include <system_error>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace
{

class StagedSourceList
{
public:
    ~StagedSourceList();
    std::FILE *open(const fs::path &filename);
    bool       publish(const fs::path &filename);

private:
    fs::path m_path;
};

StagedSourceList::~StagedSourceList()
{
    if (!m_path.empty())
    {
        std::error_code error;
        fs::remove(m_path, error);
    }
}

std::FILE *StagedSourceList::open(const fs::path &filename)
{
    for (unsigned sequence = 0;; ++sequence)
    {
        fs::path path = filename;
        path += fmt::format(".trn-refresh.{}", sequence);
        if (std::FILE *file = std::fopen(path.string().c_str(), "w+x"))
        {
            m_path = std::move(path);
            return file;
        }
        if (errno != EEXIST)
        {
            return nullptr;
        }
    }
}

bool StagedSourceList::publish(const fs::path &filename)
{
    std::error_code error;
    fs::rename(m_path, filename, error);
    if (error)
    {
        return false;
    }
    m_path.clear();
    return true;
}

} // namespace

static HashDatum source_file_hash_datum(SourceFile *source_file, std::size_t index)
{
    return {reinterpret_cast<char *>(source_file), static_cast<unsigned>(index)};
}

static SourceFile *source_file_from_hash(HashDatum data)
{
    return reinterpret_cast<SourceFile *>(data.dat_ptr);
}

static std::string *source_file_line(HashDatum data)
{
    SourceFile *source_file = source_file_from_hash(data);
    return &source_file->m_lines[data.dat_len];
}

static long source_file_position(HashDatum data)
{
    SourceFile *source_file = source_file_from_hash(data);
    return source_file->m_line_positions[data.dat_len];
}

static int source_file_cmp(std::string_view key, HashDatum data)
{
    const std::string *line = source_file_line(data);
    if (line->size() < key.size())
    {
        return 1;
    }
    const std::string_view line_key{line->data(), key.size()};

    return key.compare(line_key);
}

int SourceFile::open(const fs::path &filename, std::string_view fetch_cmd, std::string_view server,
                     std::string_view first_line)
{
    StagedSourceList                                   staged;
    std::unique_ptr<std::FILE, decltype(&std::fclose)> file{nullptr, std::fclose};
    long        pos = 0;
    std::time_t now = std::time(nullptr);
    bool        use_first_line = false;
    const bool  has_filename = !filename.empty();
    bool        use_server = !server.empty();

    if (has_filename && use_server)
    {
        if (!m_refetch_secs)
        {
            use_server = false;
            file.reset(std::fopen(filename.string().c_str(), "r"));
            g_progress.todo = 0;
        }
        else if (now - m_last_fetch > m_refetch_secs && (m_refetch_secs != 2 || !m_last_fetch))
        {
            fmt::print("Getting {} file from {}.", fetch_cmd, server);
            std::fflush(stdout);
            if (!(g_nntp.link.flags & NNTP_NEW_CMD_OK))
            {
                use_first_line = !first_line.empty();
            }
            else if (nntp_list(fetch_cmd, "") < 0)
            {
                fmt::print("\nCan't get {} file from server: \n{}\n", fetch_cmd, g_nntp.ser_line);
                term_down(2);
                return 0;
            }
            file.reset(staged.open(filename));
            if (!file)
            {
                nntp_finish_list();
            }
            else if (g_net_speed > 8)
            {
                g_progress.todo = 0;
            }
        }
        else
        {
            use_server = false;
            file.reset(std::fopen(filename.string().c_str(), "r+"));
            if (!file)
            {
                m_refetch_secs = 0;
                file.reset(std::fopen(filename.string().c_str(), "r"));
            }
            g_progress.todo = 0;
        }
        if (!use_server && (m_refetch_secs & 3))
        {
            m_refetch_secs += 365L * 24 * 60 * 60;
        }
    }
    else if (has_filename)
    {
        file.reset(std::fopen(filename.string().c_str(), "r"));
        g_progress.todo = 0;
    }

    if (has_filename && !file)
    {
        fmt::print("Can't open {}\n", filename.string());
        term_down(1);
        return 0;
    }
    g_progress.set_spin(g_progress.todo > 0 ? SPIN_BAR_GRAPH : SPIN_FOREGROUND);

    if (!has_filename)
    {
        close();
        m_hp = new HashTable(3001, source_file_cmp);
        g_progress.set_spin(SPIN_OFF);
        return 1;
    }

    fs::path                 opened_filename = fs::absolute(filename);
    std::FILE *const         fp = file.get();
    std::vector<std::string> lines;
    std::vector<long>        positions;
    std::vector<std::size_t> key_lengths;
    std::string line;
    line.reserve(LINE_BUF_LEN);
    std::string remote_line{first_line};
    remote_line.reserve(LINE_BUF_LEN);
    for (;;)
    {
        line.clear();
        if (use_server)
        {
            if (use_first_line)
            {
                line = remote_line;
                use_first_line = false;
            }
            else
            {
                NNTPGetsResult result;
                do
                {
                    result = g_nntp.gets(remote_line, LINE_BUF_LEN);
                    if (result == NGSR_ERROR)
                    {
                        fmt::print("\nError getting {} file.\n", fetch_cmd);
                        term_down(2);
                        g_progress.set_spin(SPIN_OFF);
                        return 0;
                    }
                    line += remote_line;
                } while (result == NGSR_PARTIAL_LINE);
            }
            if (g_nntp.at_list_end(line))
            {
                break;
            }
            line += '\n';
            if (std::fwrite(line.data(), 1, line.size(), fp) != line.size())
            {
                nntp_finish_list();
                g_progress.set_spin(SPIN_OFF);
                fmt::print("\nError writing the {} file {}.\n", fetch_cmd, filename.string());
                term_down(2);
                return 0;
            }
            g_progress.spin(200 * g_net_speed);
        }
        else
        {
            for (int ch = std::fgetc(fp); ch != EOF; ch = std::fgetc(fp))
            {
                line += static_cast<char>(ch);
                if (ch == '\n')
                {
                    break;
                }
            }
            if (line.empty())
            {
                break;
            }
        }

        const std::string::iterator key_end = std::find_if(line.begin(), line.end(), [](char ch)
                                                           { return std::isspace(static_cast<unsigned char>(ch)); });
        if (key_end == line.end())
        {
            continue;
        }
        const std::size_t key_len = static_cast<std::size_t>(key_end - line.begin());
        const std::size_t value_offset = key_len + 1;
        if (value_offset < line.size() && line[value_offset] != '\n' &&
            std::isspace(static_cast<unsigned char>(line[value_offset])))
        {
            const std::string::iterator value_start =
                std::find_if(line.begin() + value_offset, line.end(),
                             [](char ch) { return ch == '\n' || !std::isspace(static_cast<unsigned char>(ch)); });
            line.erase(value_offset, static_cast<std::size_t>(value_start - line.begin()) - value_offset);
        }
        std::size_t line_end = line.find('\n', value_offset);
        if (line_end == std::string::npos)
        {
            line_end = line.size();
        }
        for (std::size_t offset = std::min(value_offset + 1, line_end); offset < line_end;)
        {
            const std::string_view text = std::string_view{line}.substr(offset, line_end - offset);
            const std::size_t      width = static_cast<std::size_t>(byte_length_at(text));
            if (at_grey_space(text))
            {
                std::fill_n(line.begin() + offset, width, ' ');
            }
            offset += width;
        }
        const bool has_newline = line_end < line.size();
        line.resize(line_end + (has_newline ? 1 : 0));
        if (!has_newline)
        {
            line += '\n';
        }
        positions.push_back(pos);
        lines.push_back(line);
        key_lengths.push_back(key_len);
        pos += static_cast<long>(line.size());
    }
    g_progress.set_spin(SPIN_OFF);

    if (use_server)
    {
        const bool write_failed = std::fflush(fp) != 0 || std::ferror(fp);
        const bool close_failed = std::fclose(file.release()) != 0;
        if (write_failed || close_failed)
        {
            fmt::print("\nError writing the {} file {}.\n", fetch_cmd, filename.string());
            term_down(2);
            return 0;
        }
        // On Windows the previous stream must be closed before replacement.
        const bool was_open = m_fp != nullptr;
        if (was_open)
        {
            std::fclose(m_fp);
            m_fp = nullptr;
        }
        if (!staged.publish(filename))
        {
            if (was_open)
            {
                m_fp = std::fopen(m_filename.string().c_str(), m_refetch_secs ? "r+" : "r");
                if (!m_fp && m_refetch_secs)
                {
                    m_fp = std::fopen(m_filename.string().c_str(), "r");
                }
            }
            fmt::print("\nCan't replace the {} file {}.\n", fetch_cmd, filename.string());
            term_down(2);
            return 0;
        }
        file.reset(std::fopen(filename.string().c_str(), "r+"));
        if (!file)
        {
            close();
            fmt::print("\nCan't reopen the {} file {}.\n", fetch_cmd, filename.string());
            term_down(2);
            return 0;
        }
        m_last_fetch = now;
        if (m_refetch_secs & 3)
        {
            m_refetch_secs += 365L * 24 * 60 * 60;
        }
        newline();
    }
    std::fseek(file.get(), 0L, SEEK_SET);
    close();
    m_filename = std::move(opened_filename);
    m_fp = file.release();
    m_lines = std::move(lines);
    m_line_positions = std::move(positions);
    m_hp = new HashTable(3001, source_file_cmp);
    for (std::size_t index = 0; index < m_lines.size(); ++index)
    {
        m_hp->store(std::string_view{m_lines[index]}.substr(0, key_lengths[index]),
                    source_file_hash_datum(this, index));
    }

    return use_server ? 2 : 1;
}

std::string_view SourceFile::append(std::string_view line, int key_len)
{
    const long pos = m_lines.empty() ? 0 : m_line_positions.back() + static_cast<long>(m_lines.back().size());

    std::string       stored_line{line};
    const std::size_t content_pos = static_cast<std::size_t>(key_len + 1);
    const char        content_start = content_pos < stored_line.size() ? stored_line[content_pos] : '\0';
    if (m_fp && m_refetch_secs && content_start != '\n')
    {
        std::fseek(m_fp, 0, 2);
        std::fwrite(line.data(), 1, line.size(), m_fp);
    }

    if (content_start != '\n' && std::isspace(static_cast<unsigned char>(content_start)))
    {
        std::size_t value_begin = content_pos + 1;
        while (value_begin < stored_line.size() && stored_line[value_begin] != '\n' &&
               std::isspace(static_cast<unsigned char>(stored_line[value_begin])))
        {
            ++value_begin;
        }
        stored_line.erase(content_pos, value_begin - content_pos);
    }

    std::size_t line_end = std::min(content_pos + 1, stored_line.size());
    while (line_end < stored_line.size() && stored_line[line_end] != '\0' && stored_line[line_end] != '\n')
    {
        const std::string_view text = std::string_view{stored_line}.substr(line_end);
        const std::size_t      width = static_cast<std::size_t>(byte_length_at(text));
        if (at_grey_space(text))
        {
            std::fill_n(stored_line.begin() + line_end, width, ' ');
        }
        line_end += width;
    }

    const bool has_newline = line_end < stored_line.size() && stored_line[line_end] == '\n';
    stored_line.resize(line_end + (has_newline ? 1 : 0));
    if (!has_newline)
    {
        stored_line.push_back('\n');
    }

    const std::size_t index = m_lines.size();
    m_line_positions.push_back(pos);
    m_lines.push_back(std::move(stored_line));
    const std::string &stored = m_lines.back();
    m_hp->store(std::string_view{stored.data(), static_cast<std::size_t>(key_len)},
                source_file_hash_datum(this, index));

    return stored;
}

static fs::file_time_type time_t_to_file_time(std::time_t time)
{
    using namespace std::chrono;
    const seconds system_seconds{time - system_clock::to_time_t(system_clock::time_point{})};

    // The supported file clocks differ from system_clock by whole seconds.
    // Bracket the sample so a delay crossing the rounding boundary is retried.
    for (;;)
    {
        const system_clock::duration       before = system_clock::now().time_since_epoch();
        const fs::file_time_type::duration file_now = fs::file_time_type::clock::now().time_since_epoch();
        const seconds                      offset = round<seconds>(before - file_now);
        if (offset == round<seconds>(system_clock::now().time_since_epoch() - file_now))
        {
            return fs::file_time_type{duration_cast<fs::file_time_type::duration>(system_seconds - offset)};
        }
    }
}

void SourceFile::end_append(const fs::path &filename)
{
    if (m_fp && m_refetch_secs)
    {
        std::fflush(m_fp);

        if (m_last_fetch && !filename.empty())
        {
            std::error_code error;
            fs::last_write_time(filename, time_t_to_file_time(m_last_fetch), error);
        }
    }
}

SourceFile::Line SourceFile::lookup(std::string_view key)
{
    const HashDatum data = g_hash_cursor.fetch(m_hp, key);
    if (!data.dat_ptr)
    {
        return {};
    }
    return {source_file_line(data), source_file_position(data)};
}

void SourceFile::visit_lines(const std::function<SourceLineVisitor> &visitor)
{
    g_hash_cursor.walk(m_hp,
                       [&visitor](int, HashDatum *data)
                       {
                           visitor(*source_file_line(*data));
                           return 0;
                       });
}

bool SourceFile::visit_stored_lines(const std::function<SourceLineVisitor> &visitor) const
{
    if (!m_hp)
    {
        return false;
    }
    for (const std::string &line : m_lines)
    {
        visitor(line);
    }
    return true;
}

std::string SourceFile::refetch_description() const
{
    if (m_refetch_secs)
    {
        const std::string refetch_text = secs_to_text(m_refetch_secs);
        if (refetch_text != "never")
        {
            return fmt::format(" (refetch{} {})", refetch_text == "missing" ? " if" : ":", refetch_text);
        }
    }
    return {};
}

void SourceFile::close()
{
    if (m_fp)
    {
        std::fclose(m_fp);
        m_fp = nullptr;
    }
    if (m_hp)
    {
        delete m_hp;
        m_hp = nullptr;
    }
    m_lines.clear();
    m_line_positions.clear();
    m_filename.clear();
}
