#include "singleinstance.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>

namespace {
const QString Name = "org.omastudy.Omastudy", Path = "/org/omastudy/Omastudy";
}

bool SingleInstance::acquire() {
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return true;  // nobody to ask, nobody to find us
    bus.registerObject(Path, this, QDBusConnection::ExportScriptableSlots);
    const auto reply = bus.interface()->registerService(Name, QDBusConnectionInterface::DontQueueService);
    return reply.isValid() ? reply.value() == QDBusConnectionInterface::ServiceRegistered : true;
}

bool SingleInstance::call(const QString &method, const QVariantList &arguments) {
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.interface()->isServiceRegistered(Name))
        return false;
    QDBusMessage message = QDBusMessage::createMethodCall(Name, Path, Name, method);
    message.setArguments(arguments);
    return bus.call(message, QDBus::Block, 3000).type() == QDBusMessage::ReplyMessage;
}
