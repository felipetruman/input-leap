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

#pragma once

#include "inputleap/IClipboard.h"

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace inputleap {

/// Helpers for exchanging clipboard data with the XDG desktop portal. They only deal with mime
/// types and file descriptors, the portal session itself is owned by PortalRemoteDesktop.
namespace portal_clipboard {

/// Returns the format that is transferred as the given mime type, if supported.
std::optional<IClipboard::EFormat> format_for_mime_type(const std::string& mime_type);

/// Returns the mime types to advertise for the formats present in the clipboard.
std::vector<std::string> mime_types_for_clipboard(const IClipboard& clipboard);

/// Picks what to read from a selection offering the given mime types: at most one mime type per
/// format. Empty if nothing is supported or if the selection is marked as a password.
std::vector<std::pair<IClipboard::EFormat, std::string>>
    select_mime_types(const std::vector<std::string>& offered);

/// Reads until EOF. Returns nothing on error, if there is more than max_size data or if EOF isn't
/// reached before the timeout: incomplete data is never returned. Does not close the fd.
std::optional<std::string> read_all(int fd, std::size_t max_size,
                                    std::chrono::milliseconds timeout);

/// Writes all data, returns false on error or timeout. Does not close the fd.
bool write_all(int fd, const std::string& data, std::chrono::milliseconds timeout);

} // namespace portal_clipboard
} // namespace inputleap
