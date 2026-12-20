#pragma once

#include <QObject>
#include <QString>

// The app's language: "system" follows Omarchy's, through a link to its file,
// and "en" or "pt-BR" is a file of our own. The Translator reads either.
class LanguageChoice : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString choice READ choice NOTIFY changed)

public:
    explicit LanguageChoice(const QString &file = {}, const QString &system = {}, QObject *parent = nullptr);
    QString file() const { return m_file; }
    QString choice() const;
    Q_INVOKABLE bool choose(const QString &choice);

signals:
    void changed();

private:
    QString m_file, m_system;
};
