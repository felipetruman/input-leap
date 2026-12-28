/*  InputLeap -- mouse and keyboard sharing utility
    Copyright (C) InputLeap contributors

    This package is free software; you can redistribute it and/or
    modify it under the terms of the GNU General Public License
    found in the file LICENSE that should have accompanied this file.

    This package is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "platform/PortalClipboard.h"

#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

namespace inputleap {
namespace portal_clipboard {

namespace {

using Clock = std::chrono::steady_clock;

struct MimeType {
    IClipboard::EFormat format;
    const char* name;
};

// In order of preference for each format.
const MimeType s_mime_types[] = {
    {IClipboard::kText, "text/plain;charset=utf-8"},
    {IClipboard::kText, "UTF8_STRING"},
    {IClipboard::kText, "text/plain"},
    {IClipboard::kHTML, "text/html"},
};

// Set by password managers to keep a selection out of clipboard histories and the like.
const char s_password_hint[] = "x-kde-passwordManagerHint";

// The transfer has a deadline, so a read() or write() must never block.
bool set_non_blocking(int fd)
{
    int flags = fcntl(fd, F_GETFL);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) >= 0;
}

bool wait_for(int fd, short events, Clock::time_point deadline)
{
    while (true) {
        auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
        if (left.count() <= 0) {
            return false;
        }
        pollfd pfd{fd, events, 0};
        int ret = poll(&pfd, 1, static_cast<int>(left.count()));
        if (ret > 0) {
            return true; // errors and hangups are reported by the following read() or write()
        }
        if (ret < 0 && errno != EINTR) {
            return false;
        }
    }
}

bool should_retry()
{
    return errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK;
}

} // namespace

std::optional<IClipboard::EFormat> format_for_mime_type(const std::string& mime_type)
{
    for (const auto& entry : s_mime_types) {
        if (mime_type == entry.name) {
            return entry.format;
        }
    }
    return {};
}

std::vector<std::string> mime_types_for_clipboard(const IClipboard& clipboard)
{
    std::vector<std::string> result;
    if (!clipboard.open(0)) {
        return result;
    }
    for (const auto& entry : s_mime_types) {
        if (clipboard.has(entry.format)) {
            result.push_back(entry.name);
        }
    }
    clipboard.close();
    return result;
}

std::vector<std::pair<IClipboard::EFormat, std::string>>
    select_mime_types(const std::vector<std::string>& offered)
{
    auto is_offered = [&](const char* name) {
        return std::find(offered.begin(), offered.end(), name) != offered.end();
    };

    std::vector<std::pair<IClipboard::EFormat, std::string>> result;
    if (is_offered(s_password_hint)) {
        return result;
    }
    for (const auto& entry : s_mime_types) {
        bool has_format = std::any_of(result.begin(), result.end(), [&](const auto& selected) {
            return selected.first == entry.format;
        });
        if (!has_format && is_offered(entry.name)) {
            result.emplace_back(entry.format, entry.name);
        }
    }
    return result;
}

std::optional<std::string> read_all(int fd, std::size_t max_size,
                                    std::chrono::milliseconds timeout)
{
    const auto deadline = Clock::now() + timeout;
    if (!set_non_blocking(fd)) {
        return {};
    }

    std::string data;
    char buffer[16384];
    while (wait_for(fd, POLLIN, deadline)) {
        auto count = read(fd, buffer, sizeof(buffer));
        if (count == 0) {
            return data;
        }
        if (count < 0) {
            if (should_retry()) {
                continue;
            }
            return {};
        }
        if (static_cast<std::size_t>(count) > max_size - data.size()) {
            return {};
        }
        data.append(buffer, count);
    }
    return {};
}

bool write_all(int fd, const std::string& data, std::chrono::milliseconds timeout)
{
    const auto deadline = Clock::now() + timeout;
    if (!set_non_blocking(fd)) {
        return false;
    }

    std::size_t written = 0;
    while (written < data.size()) {
        if (!wait_for(fd, POLLOUT, deadline)) {
            return false;
        }
        auto count = write(fd, data.data() + written, data.size() - written);
        if (count >= 0) {
            written += count;
        } else if (!should_retry()) {
            return false;
        }
    }
    return true;
}

} // namespace portal_clipboard
} // namespace inputleap
