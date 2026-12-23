#include "portalfilepicker.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QUrl>

namespace {

const QString Portal = "org.freedesktop.portal.Desktop", Request = "org.freedesktop.portal.Request";

struct FilterRule {
    uint type;
    QString pattern;
};
struct FileFilter {
    QString name;
    QList<FilterRule> rules;
};

QDBusArgument &operator<<(QDBusArgument &argument, const FilterRule &rule) {
    argument.beginStructure();
    argument << rule.type << rule.pattern;
    argument.endStructure();
    return argument;
}
const QDBusArgument &operator>>(const QDBusArgument &argument, FilterRule &rule) {
    argument.beginStructure();
    argument >> rule.type >> rule.pattern;
    argument.endStructure();
    return argument;
}
QDBusArgument &operator<<(QDBusArgument &argument, const FileFilter &filter) {
    argument.beginStructure();
    argument << filter.name << filter.rules;
    argument.endStructure();
    return argument;
}
const QDBusArgument &operator>>(const QDBusArgument &argument, FileFilter &filter) {
    argument.beginStructure();
    argument >> filter.name >> filter.rules;
    argument.endStructure();
    return argument;
}

} // namespace

PortalFilePicker::PortalFilePicker(QObject *parent) : FilePicker(parent) {
    qDBusRegisterMetaType<FilterRule>();
    qDBusRegisterMetaType<QList<FilterRule>>();
    qDBusRegisterMetaType<FileFilter>();
    qDBusRegisterMetaType<QList<FileFilter>>();
}

PortalFilePicker::~PortalFilePicker() { closePending(); }

bool PortalFilePicker::listenTo(const QString &path) {
    m_pendingPath = path;
    return QDBusConnection::sessionBus().connect(Portal, path, Request, "Response", this, SLOT(handleResponse(uint, QVariantMap)));
}

void PortalFilePicker::closePending() {
    if (!m_pendingPath.isEmpty())
        QDBusConnection::sessionBus().send(QDBusMessage::createMethodCall(Portal, m_pendingPath, Request, "Close"));
}

void PortalFilePicker::openPdf() { request(tr("Choose the syllabus"), false); }

void PortalFilePicker::openFolder(const QString &title) { request(title, true); }

void PortalFilePicker::request(const QString &title, bool folder) {
    // A dialog whose answer never came must not block every later one.
    closePending();
    clearPending();

    QDBusConnection bus = QDBusConnection::sessionBus();
    const QString token = QString("omastudy_%1").arg(QRandomGenerator::global()->generate());
    const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QByteArray start = (QDir(folder ? documents : downloads).exists() ? (folder ? documents : downloads) : QDir::homePath()).toUtf8();
    start.append('\0');
    QVariantMap options{{"handle_token", token}, {"modal", true}, {"multiple", false}, {"current_folder", start}};
    if (folder)
        options["directory"] = true;
    else
        options["filters"] = QVariant::fromValue(QList<FileFilter>{{"PDF", {{1, "application/pdf"}, {0, "*.pdf"}}}});
    m_folder = folder;

    // Subscribed at the path the portal will derive from the token before the
    // call is made, so an answer can't slip past.
    QString sender = bus.baseService().mid(1);
    sender.replace('.', '_');
    if (!listenTo("/org/freedesktop/portal/desktop/request/" + sender + '/' + token)) {
        clearPending();
        emit failed(tr("The file dialog isn't available."));
        return;
    }
    const int generation = ++m_generation;
    QDBusMessage call = QDBusMessage::createMethodCall(Portal, "/org/freedesktop/portal/desktop", "org.freedesktop.portal.FileChooser", "OpenFile");
    call << QString() << title << options;
    m_watcher = new QDBusPendingCallWatcher(bus.asyncCall(call), this);
    connect(m_watcher, &QDBusPendingCallWatcher::finished, this, [this, generation](QDBusPendingCallWatcher *watcher) {
        const QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        watcher->deleteLater();
        if (m_watcher == watcher)
            m_watcher = nullptr;
        if (generation != m_generation || m_pendingPath.isEmpty())
            return;
        if (reply.isError()) {
            clearPending();
            emit failed(tr("The file dialog isn't available."));
        } else if (const QString path = reply.value().path(); path != m_pendingPath) {
            // Old portals answer on a path of their own.
            clearPending();
            listenTo(path);
        }
    });
}

void PortalFilePicker::handleResponse(uint response, const QVariantMap &results) {
    clearPending();
    const QStringList uris = results.value("uris").toStringList();
    if (response == 0 && !uris.isEmpty())
    {
        const QString path = QUrl(uris.first()).toLocalFile();
        m_folder ? emit folderSelected(path) : emit selected(path);
    }
}

void PortalFilePicker::clearPending() {
    if (m_watcher) {
        m_watcher->deleteLater();
        m_watcher = nullptr;
    }
    if (!m_pendingPath.isEmpty())
        QDBusConnection::sessionBus().disconnect(Portal, m_pendingPath, Request, "Response", this, SLOT(handleResponse(uint, QVariantMap)));
    m_pendingPath.clear();
}
