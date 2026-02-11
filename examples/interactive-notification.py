#!/usr/bin/python3

################################################################################
##3456789 123456789 123456789 123456789 123456789 123456789 123456789 123456789
##      10        20        30        40        50        60        70        80
##
## Info:
##    Example of how to use libnotify correctly
##
## Run:
##    chmod +x interactive-notification.py
##    ./interactive-notification.py
##
## Copyright 2013 Canonical Ltd.
##
## Author:
##    Mirco "MacSlow" Mueller <mirco.mueller@canonical.com>
##
## This program is free software: you can redistribute it and/or modify it
## under the terms of the GNU General Public License version 3, as published
## by the Free Software Foundation.
##
## This program is distributed in the hope that it will be useful, but
## WITHOUT ANY WARRANTY; without even the implied warranties of
## MERCHANTABILITY, SATISFACTORY QUALITY, or FITNESS FOR A PARTICULAR
## PURPOSE.  See the GNU General Public License for more details.
##
## You should have received a copy of the GNU General Public License along
## with this program.  If not, see <http://www.gnu.org/licenses/>.
##
################################################################################

import os
import signal
import sys
import notify2
import dbus
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib
import example

def action_callback (notification, action):
    if action == "action_id":
        print("Triggering action")
    else:
        print("That should not have happened (action_id)!")

def pushNotification (icon, value):
    n = notify2.Notification ("Interactive notification",
                               "Click this notification to trigger the attached action.",
                               icon);
    n.set_hint_string ("x-lomiri-switch-to-application", value);
    n.set_hint_string ("x-lomiri-secondary-icon", "message");
    n.add_action ("action_id", "dummy", action_callback);
    return n

if __name__ == '__main__':
    dbus_loop = DBusGMainLoop ()
    if not notify2.init ("interactive-notification", mainloop=dbus_loop):
        sys.exit (1)

    # call this so we can safely use capabilities dictionary later
    example.initCaps ()

    # show what's supported
    example.printCaps ()

    # try the icon-summary-body case
    loop = GLib.MainLoop ()

    def quit_app (sig, stack):
        loop.quit ()
    signal.signal (signal.SIGUSR1, quit_app)

    n = pushNotification (os.getcwd() + "/assets/avatar4.jpg", "true")
    n.connect ("closed", example.closedHandler)
    n.show ()
    loop.run ()
