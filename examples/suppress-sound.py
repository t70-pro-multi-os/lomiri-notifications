#!/usr/bin/python3

################################################################################
##3456789 123456789 123456789 123456789 123456789 123456789 123456789 123456789
##      10        20        30        40        50        60        70        80
##
## Info: 
##    Example of how to use libnotify correctly
##
## Run:
##    chmod +x suppress-sound.py
##    ./suppress-sound.py
##
## Copyright 2014 Canonical Ltd.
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
	if not notify2.init ("suppress-sound", mainloop=dbus_loop):
		sys.exit (1)

	# call this so we can safely use capabilities dictionary later
	example.initCaps ()

	# show what's supported
	example.printCaps ()

	loop = GLib.MainLoop ()

	def quit_app (sig, stack):
		loop.quit ()
	signal.signal (signal.SIGUSR1, quit_app)

	# try suppress-sound support
	n = notify2.Notification ("Lotsof N. Oise",
				   "With the popping up of this notification, you should NOT hear a sound being played.",
				   os.getcwd() + "/assets/avatar2.jpg")
	n.set_hint_string ("sound-file", "/usr/share/sounds/ubports/notifications/Slick.ogg")
	n.set_hint_string ("suppress-sound", "true")
	n.show ()
	n.connect ("closed", example.closedHandler)
	loop.run ()
