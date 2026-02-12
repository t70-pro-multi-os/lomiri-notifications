#!/usr/bin/python3

################################################################################
##3456789 123456789 123456789 123456789 123456789 123456789 123456789 123456789
##      10        20        30        40        50        60        70        80
##
## Info: 
##    Example of how to use libnotify correctly
##
## Run:
##    chmod +x icon-summary-body.py
##    ./icon-summary-body.py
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

if __name__ == '__main__':
        dbus_loop = DBusGMainLoop ()
        if not notify2.init ("icon-summary-body", mainloop=dbus_loop):
                sys.exit (1)

        # call this so we can safely use capabilities dictionary later
        example.initCaps ()

        # show what's supported
        example.printCaps ()

        loop = GLib.MainLoop ()

        def quit_app (sig, stack):
            loop.quit ()
        signal.signal (signal.SIGUSR1, quit_app)

        # try the icon-summary-body case
        n = notify2.Notification ("Bro Coly",
                                   "Hey pal, what's up with the party "
                                   "next weekend? Will you join me "
                                   "and Anna?",
                                   os.getcwd() + "/assets/avatar2.jpg")
        n.set_hint_string ("x-lomiri-secondary-icon", "message")
        n.show ()
        n.connect ("closed", example.closedHandler)
        loop.run ()
