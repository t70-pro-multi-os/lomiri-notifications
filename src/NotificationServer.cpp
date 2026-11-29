/*
 * Copyright (C) 2013-2016 Canonical Ltd.
 *
 * Authors:
 *    Jussi Pakkanen <jussi.pakkanen@canonical.com>
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 3, as published
 * by the Free Software Foundation.
 *
 * This library is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
 * details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "NotificationModel.h"
#include "NotificationServer.h"
#include "Notification.h"
#include <NotificationsAdaptor.h>
#include <QDBusMetaType>
#include <QDebug>
#include <QDBusConnectionInterface>
#include <QSharedPointer>

static const char* LOCAL_OWNER = "local";

#ifdef UBUNTU_HINT_COMPAT
static const char *compat_hints[][2] = {
    { VALUE_TINT_COMPAT_HINT, VALUE_TINT_HINT },
    { TRUNCATION_COMPAT_HINT, TRUNCATION_HINT },
    { SNAP_COMPAT_HINT, SNAP_HINT },
    { SECONDARY_ICON_COMPAT_HINT, SECONDARY_ICON_HINT },
    { NON_SHAPED_ICON_COMPAT_HINT, NON_SHAPED_ICON_HINT },
    { INTERACTIVE_COMPAT_HINT, INTERACTIVE_HINT },
    { TIMEOUT_COMPAT_HINT, TIMEOUT_HINT },
    { SWIPE_COMPAT_HINT, SWIPE_HINT },
    { 0, 0 }
};
#endif // UBUNTU_HINT_COMPAT

static bool isAuthorised(const QString& clientId, const QSharedPointer<Notification> &notification)
{
    return (clientId == LOCAL_OWNER) || (notification->getClientId() == clientId);
}

NotificationServer::NotificationServer(const QDBusConnection& connection, NotificationModel &m, QObject *parent) :
    QObject(parent), model(m), idCounter(0), m_connection(connection) {

    DBusTypes::registerNotificationMetaTypes();

    // Memory managed by Qt
    new NotificationsAdaptor(this);

    m_watcher.setConnection(m_connection);
    m_watcher.setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(&m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, &NotificationServer::serviceUnregistered);

    connect(this, SIGNAL(dataChanged(unsigned int)), &m, SLOT(onDataChanged(unsigned int)));

    if(!m_connection.registerObject(DBUS_PATH, this)) {
        qWarning() << "Could not register to DBus object.";
    }

    QDBusConnectionInterface *iface = m_connection.interface();
    auto reply = iface->registerService(DBUS_SERVICE_NAME, QDBusConnectionInterface::ReplaceExistingService,
                                        QDBusConnectionInterface::DontAllowReplacement);
    if(!reply.isValid() || reply.value() != QDBusConnectionInterface::ServiceRegistered) {
        qWarning() << "Notification DBus name already taken.";
    }
}

NotificationServer::~NotificationServer() {
    m_connection.unregisterService(DBUS_SERVICE_NAME);
}

void NotificationServer::invokeAction(unsigned int id, const QString &action) {
    Q_EMIT ActionInvoked(id, action);
}

QStringList NotificationServer::GetCapabilities() const {
    QStringList capabilities;
    // Standard capabilities
    capabilities.push_back("actions");
    capabilities.push_back("body");
    capabilities.push_back("body-markup");
    capabilities.push_back("icon-static");
    capabilities.push_back("persistence");
    capabilities.push_back("sound");
    // Standard hints advertised as capabilities
    // TODO: investigate removal or adding vendor-specific prefix
    capabilities.push_back(SOUND_HINT);
    capabilities.push_back(SUPPRESS_SOUND_HINT);
    capabilities.push_back(URGENCY_HINT);
    // Non-standard hints/capabilities
    // TODO: investigate removal or adding vendor-specific prefix
    capabilities.push_back(VALUE_HINT);
    // Vendor-specific hints advertised as capabilities
    capabilities.push_back(VALUE_TINT_HINT);
    capabilities.push_back(SYNCH_HINT);
    capabilities.push_back(ICON_ONLY_HINT);
    capabilities.push_back(AFFIRMATIVE_TINT_HINT);
    capabilities.push_back(REJECTION_TINT_HINT);
    capabilities.push_back(TRUNCATION_HINT);
    capabilities.push_back(SNAP_HINT);
    capabilities.push_back(SECONDARY_ICON_HINT);
    capabilities.push_back(NON_SHAPED_ICON_HINT);
    capabilities.push_back(MENU_MODEL_HINT);
    capabilities.push_back(INTERACTIVE_HINT);
    capabilities.push_back(TIMEOUT_HINT);
    capabilities.push_back(SWIPE_HINT);
#ifdef UBUNTU_HINT_COMPAT
    for (int i = 0; compat_hints[i][0] != 0; i++) {
        capabilities.push_back(compat_hints[i][0]);
    }
#endif // UBUNTU_HINT_COMPAT

    return capabilities;
}

NotificationDataList NotificationServer::GetNotifications(const QString &app_name) {
    NotificationDataList results;
    Q_FOREACH(const auto &notification, model.getAllNotifications()) {
        NotificationData data;
        data.appName = app_name;
        data.id = notification->getID();
        data.appIcon = notification->getIcon();
        data.summary = notification->getSummary();
        data.body = notification->getBody();
        data.actions = notification->getActions()->getRawActions();
        data.hints = notification->getHints();
        data.expireTimeout = notification->getDisplayTime();

        results << data;
    }

    return results;
}

QSharedPointer<Notification> NotificationServer::buildNotification(NotificationID id, const QVariantMap &hints) {
    int expireTimeout = 0;
    Notification::Urgency urg = Notification::Urgency::Low;
    if(hints.find(URGENCY_HINT) != hints.end()) {
        QVariant u = hints[URGENCY_HINT];
        if(!u.canConvert(
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
            QMetaType::fromType<int>()
#else
            QVariant::Int
#endif
        )) {
            fprintf(stderr, "Invalid urgency value.\n");
        } else {
            urg = (Notification::Urgency) u.toInt();
        }
    }
    Notification::Type ntype = Notification::Type::Ephemeral;
    expireTimeout = 5000;
    if(hints.find(SYNCH_HINT) != hints.end()) {
        expireTimeout = 3000;
        ntype = Notification::Type::Confirmation;
    } else if (hints.find(SNAP_HINT) != hints.end()) {
        QVariant u = hints[TIMEOUT_HINT];
        if(!u.canConvert(
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
            QMetaType::fromType<int>()
#else
            QVariant::Int
#endif
        )) {
            expireTimeout = 60000;
        } else {
            expireTimeout = u.toInt();
        }

        ntype = Notification::Type::SnapDecision;
    } else if(hints.find(INTERACTIVE_HINT) != hints.end()) {
        ntype = Notification::Type::Interactive;
        expireTimeout = 5000;
    }

    // critical or resident notifications should have infinite timeout
    if (urg == Notification::Urgency::Critical
          || hints.find(RESIDENT_HINT) != hints.end()) {
        expireTimeout = -1;
    }

    QSharedPointer<Notification> n(new Notification(id, expireTimeout, urg, ntype, this), &QObject::deleteLater);
    connect(n.data(), SIGNAL(dataChanged(unsigned int)), this, SLOT(onDataChanged(unsigned int)));
    connect(n.data(), SIGNAL(completed(unsigned int)), this, SLOT(onCompleted(unsigned int)));

    return n;
}

void NotificationServer::incrementCounter() {
    idCounter++;
    // Spec forbids zero as return value.
    if(idCounter == 0) {
        idCounter = 1;
    }
}

QString NotificationServer::messageSender() const {
    QString sender(LOCAL_OWNER);
    if (calledFromDBus()) {
        sender = message().service();
    }
    return sender;
}

void NotificationServer::serviceUnregistered(const QString &clientId) {
    m_watcher.removeWatchedService(clientId);
    for (auto it = m_identities.begin(); it != m_identities.end();) {
        if (it.key().startsWith(clientId + QLatin1Char('\n')))
            it = m_identities.erase(it);
        else
            ++it;
    }
    const auto notifications = model.removeAllNotificationsForClient(clientId);
    Q_FOREACH(const auto &notification,  notifications) {
        Q_EMIT NotificationClosed(notification->getID(), 1);
    }
}

AppNotificationPolicy::Settings NotificationServer::appSettings(const QString &clientId, const QVariantMap &hints) {
    const QString desktopEntry = hints.value(QStringLiteral(DESKTOP_ENTRY_HINT)).toString();
    const QString key = clientId + QLatin1Char('\n') + desktopEntry;
    auto it = m_identities.constFind(key);
    AppNotificationPolicy::Identity identity;
    if (it != m_identities.constEnd()) {
        identity = it.value();
    } else {
        uint pid = 0;
        if (m_connection.interface()) {
            QDBusReply<uint> reply = m_connection.interface()->servicePid(clientId);
            if (reply.isValid())
                pid = reply.value();
        }
        identity = m_policy.identifyPid(pid, desktopEntry);
        // Unique bus names are never reused; watched senders are forgotten
        // when they go (serviceUnregistered), the rest when the cache fills.
        if (m_identities.size() >= 256)
            m_identities.clear();
        m_identities.insert(key, identity);
    }
    return m_policy.settingsFor(identity);
}

unsigned int NotificationServer::Notify(const QString &app_name, uint replaces_id,
                           const QString &app_icon, const QString &summary,
                           const QString &body, const QStringList &actions,
                           const QVariantMap &rawHints, int /* expire_timeout */) {
    const unsigned int FAILURE = 0;
    const int minActions = 4;
    const int maxActions = 14;
    //QImage icon(app_icon);
    int currentId = 0;

    bool newNotification = true;
    QString clientId = messageSender();

#ifdef UBUNTU_HINT_COMPAT
    QVariantMap hints;
    for (QVariantMap::const_iterator iter = rawHints.constBegin(); iter != rawHints.constEnd(); ++iter) {
        QString hintName = QString(iter.key());
        for (int i = 0; compat_hints[i][0] != 0; i++) {
            if (hintName == compat_hints[i][0]) {
                hintName = QString(compat_hints[i][1]);
                break;
            }
        }
        hints.insert(hintName, QVariant(iter.value()));
    }
#else
    QVariantMap hints = rawHints;
#endif // UBUNTU_HINT_COMPAT

    // The user's settings for the app that sent it (System Settings, app
    // permissions): turned off, or no bubbles (the only way the shell shows
    // these), the notification is accepted and closed at once, never shown;
    // without sounds it is shown silent.
    if (calledFromDBus() && replaces_id == 0) {
        const AppNotificationPolicy::Settings settings = appSettings(clientId, hints);
        if (!settings.enabled || !settings.bubbles) {
            incrementCounter();
            while (model.hasNotification(idCounter)) {
                incrementCounter();
            }
            const unsigned int id = idCounter;
            QMetaObject::invokeMethod(this, [this, id]() { Q_EMIT NotificationClosed(id, 2); },
                                      Qt::QueuedConnection);
            return id;
        }
        if (!settings.sounds) {
            hints.insert(QStringLiteral(SUPPRESS_SOUND_HINT), QStringLiteral("true"));
        }
    }

    QSharedPointer<Notification> notification;
    if (replaces_id != 0) {
        if (model.hasNotification(replaces_id)) {
            newNotification = false;
            notification = model.getNotification(replaces_id);
            if (!isAuthorised(clientId, notification)) {
                auto message =
                        QString::fromUtf8(
                                "Client '%1' tried to update notification %2, which it does not own.").arg(
                                clientId).arg(replaces_id);
                qWarning() << message;
                sendErrorReply(QDBusError::InvalidArgs, message);
                return FAILURE;
            }
        } else {
            notification = buildNotification(replaces_id, hints);
        }

        currentId = replaces_id;
    } else {
        incrementCounter();
        while (model.hasNotification(idCounter)) {
            incrementCounter();
        }
        notification = buildNotification(idCounter, hints);

        currentId = idCounter;
    }

    Q_ASSERT(notification);
    if(notification->getType() == Notification::Type::Interactive) {
        int numActions = actions.size();
        if(numActions != 2) {
            sendErrorReply(
                    QDBusError::InvalidArgs,
                    QString::fromUtf8(
                            "Wrong number of actions for an interactive notification. Has %1, requires 2.").arg(
                            numActions));
            return FAILURE;
        }
        notification->setActions(actions);
    }

    // Do this first because it can fail. In case we are updating an
    // existing notification exiting now means all old state is
    // preserved.
    if(notification->getType() == Notification::Type::SnapDecision) {
        int numActions = actions.size();
        if(numActions < minActions) {
            if (hints.find(MENU_MODEL_HINT) == hints.end()) {
                sendErrorReply(
                        QDBusError::InvalidArgs,
                        QString::fromUtf8(
                                "Too few strings for Snap Decisions. Has %1, requires %2.").arg(
                                numActions).arg(minActions));
                return FAILURE;
            }
        }
        if(numActions > maxActions) {
            sendErrorReply(
                    QDBusError::InvalidArgs,
                    QString::fromUtf8(
                            "Too many strings for Snap Decisions. Has %1, maximum %2.").arg(
                            numActions).arg(maxActions));
            return FAILURE;
        }
        if(numActions % 2 != 0) {
            sendErrorReply(
                    QDBusError::InvalidArgs,
                    QString::fromUtf8(
                            "Number of actions must be even, not odd."));
            return FAILURE;
        }
        notification->setActions(actions);
    }
    notification->setBody(body);
    // Per spec, image-path takes priority over app_icon. libnotify >= 0.8.4
    // only sends the notification icon this way when the server reports
    // spec version >= 1.1, leaving app_icon empty.
    // Spec 1.1 named the hint image_path; 1.2 renamed it to image-path and
    // kept image_path as a deprecated alias. Clients pick one based on our
    // reported spec version (or not at all), so accept both.
    QString icon = app_icon;
    for (const auto &imagePathHint : {QStringLiteral("image-path"), QStringLiteral("image_path")}) {
        const QString imagePath = hints.value(imagePathHint).toString();
        if (!imagePath.isEmpty()) {
            icon = imagePath;
            break;
        }
    }
    notification->setIcon(icon);
    notification->setSummary(summary);
    notification->setHints(hints);

    QVariant secondaryIcon =
#ifdef UBUNTU_HINT_COMPAT
                             (hints.find(SECONDARY_ICON_HINT) == hints.end()) ?
                             hints[SECONDARY_ICON_COMPAT_HINT] :
#endif // UBUNTU_HINT_COMPAT
                             hints[SECONDARY_ICON_HINT];
    notification->setSecondaryIcon(secondaryIcon.toString());

    QVariant value = hints[VALUE_HINT];
    notification->setValue(value.toInt());

    notification->setClientId(clientId);

    if (newNotification) {
        // Don't clean up after the command line client closes
        if (app_name != QStringLiteral("notify-send")) {
            m_watcher.addWatchedService(clientId);
        }
        model.insertNotification(notification);
    } else {
        model.notificationUpdated(currentId);
    }
    return currentId;
}

void NotificationServer::CloseNotification (unsigned int id) {

    // Sanity checking the public bus method's arguments:
    // if this was called from the bus for a notification which doesn't
    // exist or isn't owned by the caller, then reply with an error
    if (calledFromDBus()) {
        auto notification = model.getNotification(id);
        const auto clientId = messageSender();
        if (!notification || !isAuthorised(clientId, notification)) {
            auto err = QString::fromUtf8(
                "Client '%1' tried to close notification %2, which it does not own or does not exist.")
                .arg(clientId)
                .arg(id);
            qWarning() << err;
            sendErrorReply(QDBusError::InvalidArgs, err);
            return;
        }
    }

    forceCloseNotification(id);
}

void NotificationServer::forceCloseNotification (unsigned int id) {

    model.removeNotification(id);

    Q_EMIT NotificationClosed(id, 1);
}


QString NotificationServer::GetServerInformation (QString &vendor, QString &version, QString &specVersion) const {
    vendor = "UBports Foundation";
    version = "1.2";
    specVersion = "1.1";
    return "Lomiri notification server";
}

void NotificationServer::onDataChanged(unsigned int id) {
    Q_EMIT dataChanged(id);
}

void NotificationServer::onCompleted(unsigned int id) {
    CloseNotification(id);
}
