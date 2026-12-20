#include "languagechoice.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <cstdio>

LanguageChoice::LanguageChoice(const QString &file, const QString &system, QObject *parent)
    : QObject(parent),
      m_file(file.isEmpty() ? QDir::homePath() + "/.local/state/omastudy/language" : file),
      m_system(system.isEmpty() ? QDir::homePath() + "/.config/omarchy/language" : system) {
    const QFileInfo info(m_file);
    if (!info.isSymLink() && !info.exists())
        choose("system");
}

QString LanguageChoice::choice() const {
    if (QFileInfo(m_file).isSymLink())
        return "system";
    QFile file(m_file);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readLine()).trimmed() : "system";
}

// The new file takes the old one's place in one step, so nothing is ever
// written through the link into Omarchy's own file.
bool LanguageChoice::choose(const QString &choice) {
    if (choice != "system" && choice != "en" && choice != "pt-BR")
        return false;
    const QString fresh = m_file + ".new";
    QDir().mkpath(QFileInfo(m_file).absolutePath());
    QFile::remove(fresh);
    bool ok = false;
    if (choice == "system") {
        ok = QFile::link(m_system, fresh);
    } else {
        QFile file(fresh);
        ok = file.open(QIODevice::WriteOnly) && file.write(choice.toUtf8() + '\n') > 0;
    }
    ok = ok && std::rename(QFile::encodeName(fresh).constData(), QFile::encodeName(m_file).constData()) == 0;
    emit changed();
    return ok;
}
