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
#include "inputleap/Clipboard.h"

#include <gtest/gtest.h>

#include <csignal>
#include <thread>
#include <unistd.h>

namespace inputleap {

using namespace std::chrono_literals;

namespace {

using Selected = std::vector<std::pair<IClipboard::EFormat, std::string>>;

class PortalClipboardPipeTests : public ::testing::Test {
protected:
    void SetUp() override { ASSERT_EQ(pipe(fds_), 0); }

    void TearDown() override
    {
        close_end(0);
        close_end(1);
    }

    void close_end(int index)
    {
        if (fds_[index] >= 0) {
            close(fds_[index]);
            fds_[index] = -1;
        }
    }

    int fds_[2] = {-1, -1};
};

} // namespace

TEST(PortalClipboardTests, select_mime_types_picks_preferred_type_per_format)
{
    Selected expected = {{IClipboard::kText, "text/plain;charset=utf-8"},
                         {IClipboard::kHTML, "text/html"}};
    EXPECT_EQ(portal_clipboard::select_mime_types({"image/png", "text/html", "text/plain",
                                                   "UTF8_STRING", "text/plain;charset=utf-8"}),
              expected);
}

TEST(PortalClipboardTests, select_mime_types_ignores_unsupported)
{
    EXPECT_TRUE(portal_clipboard::select_mime_types({"image/png", "text/uri-list"}).empty());
    EXPECT_TRUE(portal_clipboard::select_mime_types({}).empty());
}

TEST(PortalClipboardTests, select_mime_types_ignores_passwords)
{
    EXPECT_TRUE(portal_clipboard::select_mime_types({"text/plain",
                                                     "x-kde-passwordManagerHint"}).empty());
}

TEST(PortalClipboardTests, advertised_mime_types_map_back_to_their_format)
{
    Clipboard clipboard;
    EXPECT_TRUE(portal_clipboard::mime_types_for_clipboard(clipboard).empty());

    clipboard.open(0);
    clipboard.add(IClipboard::kHTML, "<b>text</b>");
    clipboard.add(IClipboard::kBitmap, "bitmap");
    clipboard.close();

    auto mime_types = portal_clipboard::mime_types_for_clipboard(clipboard);
    ASSERT_EQ(mime_types, std::vector<std::string>{"text/html"});
    EXPECT_EQ(portal_clipboard::format_for_mime_type(mime_types[0]), IClipboard::kHTML);
    EXPECT_FALSE(portal_clipboard::format_for_mime_type("image/bmp").has_value());
}

TEST_F(PortalClipboardPipeTests, transfers_more_than_the_pipe_capacity)
{
    const std::string data(1024 * 1024, 'x');
    bool written = false;
    std::thread writer([&]() {
        written = portal_clipboard::write_all(fds_[1], data, 10s);
        close_end(1);
    });
    auto result = portal_clipboard::read_all(fds_[0], data.size(), 10s);
    writer.join();

    EXPECT_TRUE(written);
    EXPECT_TRUE(result == data);
}

TEST_F(PortalClipboardPipeTests, read_all_rejects_too_much_data)
{
    ASSERT_EQ(write(fds_[1], "12345", 5), 5);
    close_end(1);
    EXPECT_FALSE(portal_clipboard::read_all(fds_[0], 4, 10s).has_value());
}

TEST_F(PortalClipboardPipeTests, read_all_discards_partial_data_on_timeout)
{
    ASSERT_EQ(write(fds_[1], "12345", 5), 5);
    EXPECT_FALSE(portal_clipboard::read_all(fds_[0], 100, 50ms).has_value());
}

TEST_F(PortalClipboardPipeTests, write_all_times_out_if_nobody_reads)
{
    EXPECT_FALSE(portal_clipboard::write_all(fds_[1], std::string(1024 * 1024, 'x'), 50ms));
}

TEST_F(PortalClipboardPipeTests, write_all_fails_if_reader_is_gone)
{
    auto old_handler = std::signal(SIGPIPE, SIG_IGN);
    close_end(0);
    EXPECT_FALSE(portal_clipboard::write_all(fds_[1], "12345", 10s));
    std::signal(SIGPIPE, old_handler);
}

} // namespace inputleap
