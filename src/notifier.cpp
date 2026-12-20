#include "notifier.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>

namespace {
const QString Service = "org.freedesktop.Notifications", Path = "/org/freedesktop/Notifications";
}

Notifier::Notifier(QObject *parent) : QObject(parent) {
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.connect(Service, Path, Service, "ActionInvoked", this, SLOT(onAction(uint,QString)));
    bus.connect(Service, Path, Service, "ActivationToken", this, SLOT(onToken(uint,QString)));
    bus.connect(Service, Path, Service, "NotificationClosed", this, SLOT(onClosed(uint,uint)));
}

QString Notifier::soundFile() {
    const QString file = "/usr/share/sounds/freedesktop/stereo/complete.oga";
    return QFileInfo::exists(file) && !QStandardPaths::findExecutable("pw-play").isEmpty() ? file : QString();
}

// Do Not Disturb silences the notification by itself, but not our sound.
static bool quiet() {
    QFile file(QDir::homePath() + "/.local/state/omarchy/notifications/quiet.json");
    if (!file.open(QIODevice::ReadOnly))
        return false;
    for (const QJsonValue &value : QJsonDocument::fromJson(file.readAll()).object())
        if (value.isBool() && value.toBool())
            return true;
    return false;
}

void Notifier::send(const QString &title, const QString &body, bool sound) {
    QDBusMessage message = QDBusMessage::createMethodCall(Service, Path, Service, "Notify");
    message << "Omastudy" << m_last << "omastudy" << title << body << QStringList{"default", tr("Open")}
            << QVariantMap{{"desktop-entry", "omastudy"}} << -1;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, 5000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        const QDBusPendingReply<uint> reply = *watcher;
        watcher->deleteLater();
        if (reply.isError()) {
            qWarning("Can't notify: %s", qPrintable(reply.error().message()));
            emit failed();
            return;
        }
        m_last = reply.value();
    });
    if (const QString file = soundFile(); sound && !file.isEmpty() && !quiet())
        QProcess::startDetached("pw-play", {file});
}

void Notifier::onAction(uint id, const QString &) {
    if (id == m_last && id)
        emit clicked(m_token);
}

void Notifier::onToken(uint id, const QString &token) {
    if (id == m_last)
        m_token = token;
}

void Notifier::onClosed(uint id, uint) {
    if (id == m_last && id)
        emit closed();
}
