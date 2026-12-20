#pragma once

#include <QObject>
#include <QString>

// Desktop notifications, with a sound of our own since the Omarchy shell
// plays none. One at a time: each takes the place of the one before.
class Notifier : public QObject {
    Q_OBJECT

public:
    explicit Notifier(QObject *parent = nullptr);

    void send(const QString &title, const QString &body, bool sound);
    static QString soundFile();  // empty when there is nothing to play it with

signals:
    void clicked(const QString &activationToken);
    void closed();
    void failed();

private slots:
    void onAction(uint id, const QString &action);
    void onToken(uint id, const QString &token);
    void onClosed(uint id, uint reason);

private:
    uint m_last = 0;
    QString m_token;
};
