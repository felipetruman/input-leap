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

#include "config.h"

#include "mt/Thread.h"
#include "inputleap/Clipboard.h"
#include "platform/EiScreen.h"

#include <glib.h>
#include <libportal/portal.h>

#include <cstdint>
#include <mutex>

#if !HAVE_LIBPORTAL_OUTPUT_NONE
// Added in libportal ad82a74 Jun 2022, not yet released in libportal 0.6
// should be used as a patch on ≤ 0.6, and non-git
#define XDP_OUTPUT_NONE (XdpOutputType)0
#endif

namespace inputleap {

class PortalRemoteDesktop {
public:
    PortalRemoteDesktop(EiScreen *screen, IEventQueue *events);
    ~PortalRemoteDesktop();

    /// Copies the last selection made by a local application.
    bool get_clipboard(IClipboard* clipboard) const;
    /// Offers the clipboard contents to local applications.
    bool set_clipboard(const IClipboard* clipboard);

private:
    void glib_thread();
    gboolean timeout_handler();
    gboolean init_remote_desktop_session();
    void cb_init_remote_desktop_session(GObject* object, GAsyncResult* res);
    void cb_session_started(GObject* object, GAsyncResult* res);
    void cb_session_closed(XdpSession* session);
    void reconnect(unsigned int timeout=1000);

    /// g_signal_connect callback wrapper
    static void cb_session_closed_cb(XdpSession* session, gpointer data)
    {
        reinterpret_cast<PortalRemoteDesktop*>(data)->cb_session_closed(session);
    }

    int fake_eis_fd();

#if HAVE_LIBPORTAL_CLIPBOARD
    void init_clipboard();
    void disconnect_clipboard_signals();
    gboolean claim_selection();
    void cb_selection_owner_changed(const char* const* mime_types, bool session_is_owner);
    void cb_selection_transfer(const char* mime_type, std::uint32_t serial);

    static void cb_selection_owner_changed_cb(XdpSession*, char** mime_types,
                                              gboolean session_is_owner, gpointer data)
    {
        reinterpret_cast<PortalRemoteDesktop*>(data)->cb_selection_owner_changed(mime_types,
                                                                                 session_is_owner);
    }

    static void cb_selection_transfer_cb(XdpSession*, const char* mime_type, guint serial,
                                         gpointer data)
    {
        reinterpret_cast<PortalRemoteDesktop*>(data)->cb_selection_transfer(mime_type, serial);
    }
#endif

private:
    EiScreen* screen_;
    IEventQueue* events_;

    Thread* glib_thread_;
    GMainLoop* glib_main_loop_ = nullptr;

    XdpPortal* portal_ = nullptr;
    XdpSession* session_ = nullptr;
    char *session_restore_token_ = nullptr;

    guint session_signal_id_ = 0;
    guint session_iteration_ = 0; /// The number of successful sessions we've had already

#if HAVE_LIBPORTAL_CLIPBOARD
    // The session is only used from the glib thread, the main thread only accesses the members
    // protected by the mutex. This way a slow application never blocks input events.
    guint selection_owner_changed_signal_id_ = 0;
    guint selection_transfer_signal_id_ = 0;

    mutable std::mutex clipboard_mutex_;
    Clipboard clipboard_; /// The current selection, regardless of which side it comes from
    guint claim_selection_source_id_ = 0;
#endif
};

} // namespace inputleap
