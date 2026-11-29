/*
 * Copyright (C) 2026 lexia lim
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 3, as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranties of
 * MERCHANTABILITY, SATISFACTORY QUALITY, or FITNESS FOR A PARTICULAR
 * PURPOSE.  See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef APPNOTIFICATIONPOLICY_H
#define APPNOTIFICATIONPOLICY_H

#include <QSet>
#include <QSharedPointer>
#include <QString>

/* The user's per-app notification settings (com.lomiri.notifications.settings,
 * the keys System Settings and lomiri-push-service use) applied to the apps
 * that notify over org.freedesktop.Notifications: click apps, snaps, Flatpak
 * apps, AppImages and desktop apps.
 *
 * An app is known by the sender's process:
 *  - its AppArmor label: a click app (pkg_app_version) or a snap (snap.NAME.app);
 *  - a Flatpak app's systemd scope (app-flatpak-ID-N.scope; the D-Bus proxy runs
 *    in it too) or its /.flatpak-info;
 *  - APP_ID, which lomiri-app-launch puts in the environment of every app it
 *    starts (desktop apps and AppImages; it stays when Chromium moves itself to
 *    a scope of its own);
 *  - otherwise the notification's desktop-entry hint.
 * A click app's settings live at /com/lomiri/NotificationSettings/PKG/APP/,
 * every other app's at .../dpkg/ID/ (the path System Settings uses for apps
 * that are not clicks), ID being the snap name, the Flatpak id or the desktop
 * file id. Apps nobody can tell apart are not filtered. */
class AppNotificationPolicy
{
public:
    struct Identity {
        QString settingsPath;   // empty: unknown app
        QString registryEntry;  // PKG/APP/VERSION or dpkg/ID/0
        bool known() const { return !settingsPath.isEmpty(); }
    };

    struct Settings {
        bool enabled = true;
        bool sounds = true;
        bool bubbles = true;
    };

    // Where the settings are read and the apps listed (GSettings by default).
    class Store {
    public:
        virtual ~Store() {}
        // False when there is no such settings schema (nothing to apply).
        virtual bool read(const QString &path, Settings *settings) = 0;
        // Lists the app in System Settings' Notifications page.
        virtual void registerApp(const QString &entry) = 0;
    };

    explicit AppNotificationPolicy(Store *store = nullptr, const QString &procRoot = QStringLiteral("/proc"));
    ~AppNotificationPolicy();

    static Identity identify(const QString &apparmorLabel, const QString &cgroup, const QString &flatpakInfo,
                             const QString &appIdEnv, const QString &desktopEntryHint);
    Identity identifyPid(uint pid, const QString &desktopEntryHint) const;

    // The app's settings; registers the app the first time.
    Settings settingsFor(const Identity &identity);

private:
    QByteArray readProcFile(uint pid, const QString &name, int max = 65536) const;

    QSharedPointer<Store> m_store;
    QString m_procRoot;
    QSet<QString> m_registered;
};

#endif // APPNOTIFICATIONPOLICY_H
