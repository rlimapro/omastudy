#pragma once

#include <QObject>
#include <QTimer>

class Backend;

// What the bar of the desktop shows of the study under way, in a small file
// the Omarchy shell's widget follows. It is rewritten when something changes,
// and once a minute while the app is open, so a file left by a crash reads as
// an app that is gone.
class BarStatus : public QObject {
    Q_OBJECT

public:
    BarStatus(Backend *backend, const QString &path, QObject *parent = nullptr);
    static QString standardPath();
    void write(bool open = true);

private:
    Backend *m_backend;
    QString m_path;
    QTimer m_soon, m_beat;
};
