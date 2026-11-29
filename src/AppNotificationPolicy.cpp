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

#include "AppNotificationPolicy.h"

#include <QFile>
#include <QRegularExpression>
#include <QStringList>

#undef signals
#include <gio/gio.h>

namespace {

const char settingsSchema[] = "com.lomiri.notifications.settings";
const char applicationsSchema[] = "com.lomiri.notifications.settings.applications";
const char basePath[] = "/com/lomiri/NotificationSettings/";

bool schemaInstalled(const char *id)
{
    GSettingsSchemaSource *source = g_settings_schema_source_get_default();
    if (!source)
        return false;
    GSettingsSchema *schema = g_settings_schema_source_lookup(source, id, TRUE);
    if (!schema)
        return false;
    g_settings_schema_unref(schema);
    return true;
}

class GSettingsStore: public AppNotificationPolicy::Store
{
public:
    bool read(const QString &path, AppNotificationPolicy::Settings *settings) override
    {
        if (!schemaInstalled(settingsSchema))
            return false;
        GSettings *gs = g_settings_new_with_path(settingsSchema, path.toUtf8().constData());
        settings->enabled = g_settings_get_boolean(gs, "enable-notifications");
        settings->sounds = g_settings_get_boolean(gs, "use-sounds-notifications");
        settings->bubbles = g_settings_get_boolean(gs, "use-bubbles-notifications");
        g_object_unref(gs);
        return true;
    }

    void registerApp(const QString &entry) override
    {
        if (!schemaInstalled(applicationsSchema))
            return;
        GSettings *gs = g_settings_new(applicationsSchema);
        gchar **apps = g_settings_get_strv(gs, "applications");
        const QByteArray e = entry.toUtf8();
        bool present = false;
        guint n = 0;
        for (; apps && apps[n]; ++n) {
            if (e == apps[n])
                present = true;
        }
        if (!present) {
            gchar **list = g_new0(gchar *, n + 2);
            for (guint i = 0; i < n; ++i)
                list[i] = g_strdup(apps[i]);
            list[n] = g_strdup(e.constData());
            g_settings_set_strv(gs, "applications", list);
            g_strfreev(list);
        }
        g_strfreev(apps);
        g_object_unref(gs);
    }
};

QString iniValue(const QString &text, const QString &group, const QString &key)
{
    bool inGroup = false;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            inGroup = line == QLatin1Char('[') + group + QLatin1Char(']');
        } else if (inGroup && line.startsWith(key + QLatin1Char('='))) {
            return line.mid(key.length() + 1).trimmed();
        }
    }
    return QString();
}

AppNotificationPolicy::Identity other(const QString &id)
{
    AppNotificationPolicy::Identity identity;
    // A GSettings path element: no slashes, nothing empty.
    if (id.isEmpty() || id.contains(QLatin1Char('/')) || id.contains(QLatin1Char('\0')))
        return identity;
    identity.settingsPath = QStringLiteral("%1dpkg/%2/").arg(QLatin1String(basePath), id);
    identity.registryEntry = QStringLiteral("dpkg/%1/0").arg(id);
    return identity;
}

} // namespace

AppNotificationPolicy::AppNotificationPolicy(Store *store, const QString &procRoot)
    : m_store(store ? store : new GSettingsStore),
      m_procRoot(procRoot)
{
}

AppNotificationPolicy::~AppNotificationPolicy()
{
}

AppNotificationPolicy::Identity AppNotificationPolicy::identify(const QString &apparmorLabel, const QString &cgroup,
                                                                const QString &flatpakInfo, const QString &appIdEnv,
                                                                const QString &desktopEntryHint)
{
    // "LABEL (enforce)", or "unconfined".
    QString label = apparmorLabel.trimmed();
    const int mode = label.indexOf(QLatin1String(" ("));
    if (mode > 0)
        label = label.left(mode);

    if (label.startsWith(QLatin1String("snap."))) {
        const QStringList parts = label.split(QLatin1Char('.'));
        if (parts.size() >= 3)
            return other(parts.at(1));
    }

    static const QRegularExpression click(QStringLiteral("^([^_/ ]+)_([^_/ ]+)_([^_/ ]+)$"));
    const QRegularExpressionMatch m = click.match(label);
    if (m.hasMatch()) {
        Identity identity;
        identity.settingsPath = QStringLiteral("%1%2/%3/").arg(QLatin1String(basePath), m.captured(1), m.captured(2));
        identity.registryEntry = QStringLiteral("%1/%2/%3").arg(m.captured(1), m.captured(2), m.captured(3));
        return identity;
    }

    static const QRegularExpression flatpakScope(QStringLiteral("app-flatpak-(.+)-[0-9]+\\.scope"));
    const QRegularExpressionMatch f = flatpakScope.match(cgroup);
    if (f.hasMatch())
        return other(f.captured(1).replace(QLatin1String("\\x2d"), QLatin1String("-")));

    const QString flatpakName = iniValue(flatpakInfo, QStringLiteral("Application"), QStringLiteral("name"));
    if (!flatpakName.isEmpty())
        return other(flatpakName);

    if (!appIdEnv.isEmpty())
        return other(appIdEnv);

    QString hint = desktopEntryHint;
    if (hint.endsWith(QLatin1String(".desktop")))
        hint.chop(8);
    return other(hint);
}

QByteArray AppNotificationPolicy::readProcFile(uint pid, const QString &name, int max) const
{
    QFile file(QStringLiteral("%1/%2/%3").arg(m_procRoot).arg(pid).arg(name));
    if (!file.open(QIODevice::ReadOnly))
        return QByteArray();
    return file.read(max);
}

AppNotificationPolicy::Identity AppNotificationPolicy::identifyPid(uint pid, const QString &desktopEntryHint) const
{
    if (pid == 0)
        return identify(QString(), QString(), QString(), QString(), desktopEntryHint);
    // QString::fromUtf8() stops at a NUL: the files are split as bytes first.
    QByteArray label = readProcFile(pid, QStringLiteral("attr/apparmor/current"), 4096);
    if (label.isEmpty())
        label = readProcFile(pid, QStringLiteral("attr/current"), 4096);
    label.replace('\0', "");
    const QString cgroup = QString::fromUtf8(readProcFile(pid, QStringLiteral("cgroup"), 16384).replace('\0', '\n'));
    const QString flatpakInfo = QString::fromUtf8(readProcFile(pid, QStringLiteral("root/.flatpak-info"), 65536));
    QString appId;
    const QList<QByteArray> environ = readProcFile(pid, QStringLiteral("environ"), 1 << 20).split('\0');
    for (const QByteArray &var : environ) {
        if (var.startsWith("APP_ID=")) {
            appId = QString::fromUtf8(var.mid(7));
            break;
        }
    }
    return identify(QString::fromUtf8(label), cgroup, flatpakInfo, appId, desktopEntryHint);
}

AppNotificationPolicy::Settings AppNotificationPolicy::settingsFor(const Identity &identity)
{
    Settings settings;
    if (!identity.known())
        return settings;
    if (!m_store->read(identity.settingsPath, &settings))
        return Settings();
    if (!m_registered.contains(identity.registryEntry)) {
        m_registered.insert(identity.registryEntry);
        m_store->registerApp(identity.registryEntry);
    }
    return settings;
}
