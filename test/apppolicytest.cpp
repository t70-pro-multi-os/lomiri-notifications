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

#include <AppNotificationPolicy.h>

#include <QDir>
#include <QFile>
#include <QHash>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTest/QtTest>

namespace {

class FakeStore: public AppNotificationPolicy::Store
{
public:
    explicit FakeStore(QHash<QString, AppNotificationPolicy::Settings> *settings, QStringList *registered,
                       bool *schema)
        : m_settings(settings), m_registered(registered), m_schema(schema) {}

    bool read(const QString &path, AppNotificationPolicy::Settings *settings) override
    {
        if (!*m_schema)
            return false;
        *settings = m_settings->value(path, AppNotificationPolicy::Settings());
        return true;
    }
    void registerApp(const QString &entry) override { m_registered->append(entry); }

private:
    QHash<QString, AppNotificationPolicy::Settings> *m_settings;
    QStringList *m_registered;
    bool *m_schema;
};

void writeFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

} // namespace

class TestAppNotificationPolicy: public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void identify_data()
    {
        QTest::addColumn<QString>("label");
        QTest::addColumn<QString>("cgroup");
        QTest::addColumn<QString>("flatpakInfo");
        QTest::addColumn<QString>("appId");
        QTest::addColumn<QString>("hint");
        QTest::addColumn<QString>("path");
        QTest::addColumn<QString>("entry");

        const QString base = QStringLiteral("/com/lomiri/NotificationSettings/");
        QTest::newRow("click") << "com.example.app_app_1.2 (enforce)" << "" << "" << "com.example.app_app_1.2" << ""
                               << base + "com.example.app/app/" << "com.example.app/app/1.2";
        QTest::newRow("snap") << "snap.firefox.firefox (enforce)" << "" << "" << "" << "firefox_firefox"
                              << base + "dpkg/firefox/" << "dpkg/firefox/0";
        QTest::newRow("snap instance") << "snap.firefox_esr.firefox (enforce)" << "" << "" << "" << ""
                                       << base + "dpkg/firefox_esr/" << "dpkg/firefox_esr/0";
        QTest::newRow("flatpak scope (D-Bus proxy)")
            << "unconfined" << "0::/user.slice/user-32011.slice/user@32011.service/app.slice/app-flatpak-org.gnome.Maps-4242.scope\n"
            << "" << "" << "" << base + "dpkg/org.gnome.Maps/" << "dpkg/org.gnome.Maps/0";
        QTest::newRow("flatpak info") << "unconfined" << "0::/" << "[Application]\nname=org.kde.kate\nruntime=x\n"
                                      << "" << "" << base + "dpkg/org.kde.kate/" << "dpkg/org.kde.kate/0";
        QTest::newRow("app launched by lomiri-app-launch (an AppImage)")
            << "unconfined" << "0::/user.slice/app.slice/app-orca-4711.scope\n" << "" << "lomiri-appimage-df4d2ee9d40d"
            << "orca" << base + "dpkg/lomiri-appimage-df4d2ee9d40d/" << "dpkg/lomiri-appimage-df4d2ee9d40d/0";
        QTest::newRow("desktop-entry hint") << "unconfined" << "" << "" << "" << "org.gnome.Evolution.desktop"
                                            << base + "dpkg/org.gnome.Evolution/" << "dpkg/org.gnome.Evolution/0";
        QTest::newRow("unknown") << "unconfined" << "0::/system.slice/foo.service" << "" << "" << ""
                                 << "" << "";
        QTest::newRow("no slashes in a path element") << "unconfined" << "" << "" << "a/b" << "" << "" << "";
    }

    void identify()
    {
        QFETCH(QString, label);
        QFETCH(QString, cgroup);
        QFETCH(QString, flatpakInfo);
        QFETCH(QString, appId);
        QFETCH(QString, hint);
        QFETCH(QString, path);
        QFETCH(QString, entry);
        const AppNotificationPolicy::Identity id = AppNotificationPolicy::identify(label, cgroup, flatpakInfo, appId, hint);
        QCOMPARE(id.settingsPath, path);
        QCOMPARE(id.registryEntry, entry);
        QCOMPARE(id.known(), !path.isEmpty());
    }

    void identifyFromProc()
    {
        QTemporaryDir proc;
        QVERIFY(proc.isValid());
        writeFile(proc.path() + "/100/attr/apparmor/current", "snap.signal-desktop.signal-desktop (enforce)\n");
        writeFile(proc.path() + "/200/attr/current", "unconfined\n");
        writeFile(proc.path() + "/200/environ",
                  QByteArray("HOME=/home/phablet") + '\0' + "APP_ID=lomiri-appimage-abc" + '\0' + "X=1" + '\0');
        writeFile(proc.path() + "/300/attr/current", "unconfined\n");

        QHash<QString, AppNotificationPolicy::Settings> settings;
        QStringList registered;
        bool schema = true;
        AppNotificationPolicy policy(new FakeStore(&settings, &registered, &schema), proc.path());
        QCOMPARE(policy.identifyPid(100, QString()).settingsPath,
                 QStringLiteral("/com/lomiri/NotificationSettings/dpkg/signal-desktop/"));
        QCOMPARE(policy.identifyPid(200, QStringLiteral("orca")).registryEntry, QStringLiteral("dpkg/lomiri-appimage-abc/0"));
        QVERIFY(!policy.identifyPid(300, QString()).known());
        QCOMPARE(policy.identifyPid(300, QStringLiteral("kate")).registryEntry, QStringLiteral("dpkg/kate/0"));
        QVERIFY(!policy.identifyPid(999, QString()).known()); // gone
    }

    void settingsAndRegistration()
    {
        QHash<QString, AppNotificationPolicy::Settings> settings;
        QStringList registered;
        bool schema = true;
        AppNotificationPolicy policy(new FakeStore(&settings, &registered, &schema));

        const AppNotificationPolicy::Identity app = AppNotificationPolicy::identify(
            QString(), QString(), QString(), QStringLiteral("lomiri-appimage-abc"), QString());
        AppNotificationPolicy::Settings off;
        off.enabled = false;
        settings.insert(app.settingsPath, off);

        QCOMPARE(policy.settingsFor(app).enabled, false);
        QCOMPARE(policy.settingsFor(app).enabled, false);
        QCOMPARE(registered, QStringList{QStringLiteral("dpkg/lomiri-appimage-abc/0")}); // once

        // Unknown apps and a missing schema change nothing.
        QCOMPARE(policy.settingsFor(AppNotificationPolicy::Identity()).enabled, true);
        schema = false;
        QCOMPARE(policy.settingsFor(app).enabled, true);
    }
};

QTEST_GUILESS_MAIN(TestAppNotificationPolicy)
#include "apppolicytest.moc"
