#pragma once

#include <QObject>

// Holds org.omastudy.Omastudy on the session bus. A second launch finds it
// taken, hands its activation token over, and leaves.
class SingleInstance : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.omastudy.Omastudy")

public:
    using QObject::QObject;
    bool acquire();  // false: another one runs
    static bool call(const QString &method, const QVariantList &arguments = {});

public slots:
    Q_SCRIPTABLE void Activate(const QString &token) { emit activated(token); }
    Q_SCRIPTABLE void Remind() { emit reminded(); }
    // Pauses or resumes the focus under way, from the desktop's bar.
    Q_SCRIPTABLE void Toggle() { emit toggled(); }

signals:
    void activated(const QString &token);
    void reminded();
    void toggled();
};
