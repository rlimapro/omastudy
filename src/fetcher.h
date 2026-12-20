#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QNetworkReply>
#include <QTimer>
#include <QUrl>

// Brings one page from an official site, and from nowhere else.
class Fetcher : public QObject {
    Q_OBJECT

public:
    explicit Fetcher(QObject *parent = nullptr);

    static bool allowed(const QUrl &url);  // https, and a domain of the list
    // What a page says, without its markup. Text struck out is law no longer
    // in force, as Planalto shows it, and goes.
    static QString textOf(const QByteArray &html, const QString &contentType);

    virtual void get(const QUrl &url);
    virtual void cancel();

signals:
    void fetched(const QUrl &url, const QByteArray &body, const QString &contentType);
    void failed(const QString &message);

private:
    QNetworkAccessManager m_network;
    void send(const QUrl &url);
    QPointer<QNetworkReply> m_reply;
    QTimer m_again;
    QUrl m_url;
    int m_left = 0;  // tries
};
