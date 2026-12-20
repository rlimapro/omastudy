#pragma once

#include <QDBusConnection>
#include <QObject>

// Tells when the computer goes to sleep and comes back, from logind (A22).
class SleepWatch : public QObject {
    Q_OBJECT

public:
    explicit SleepWatch(QObject *parent = nullptr) : QObject(parent) {
        QDBusConnection::systemBus().connect("org.freedesktop.login1", "/org/freedesktop/login1", "org.freedesktop.login1.Manager",
                                             "PrepareForSleep", this, SLOT(onSleep(bool)));
    }

signals:
    void sleeping();
    void woke();

private slots:
    void onSleep(bool going) {
        if (going)
            emit sleeping();
        else
            emit woke();
    }
};
