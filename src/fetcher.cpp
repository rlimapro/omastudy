#include "fetcher.h"

#include <QRegularExpression>
#include <QStringDecoder>
#include <QTextDocumentFragment>

namespace {

constexpr qint64 MaxBytes = 20 * 1024 * 1024;

const QStringList &domains() {
    static const QStringList list{"gov.br", "leg.br", "jus.br", "docs.python.org", "kubernetes.io", "docs.docker.com", "postgresql.org", "git-scm.com",
                                  "rfc-editor.org", "nist.gov", "owasp.org", "attack.mitre.org", "docs.oracle.com", "learn.microsoft.com", "developer.mozilla.org"};
    return list;
}

} // namespace

Fetcher::Fetcher(QObject *parent) : QObject(parent) {
    m_again.setSingleShot(true);
    connect(&m_again, &QTimer::timeout, this, [this] { send(m_url); });
}

bool Fetcher::allowed(const QUrl &url) {
    if (url.scheme() != "https" || !url.userInfo().isEmpty() || (url.port() != -1 && url.port() != 443))
        return false;
    const QString host = url.host().toLower();
    for (const QString &domain : domains())
        if (host == domain || host.endsWith('.' + domain))
            return true;
    return false;
}

QString Fetcher::textOf(const QByteArray &html, const QString &contentType) {
    static const QRegularExpression charset("charset\\s*=\\s*[\"']?([\\w-]+)", QRegularExpression::CaseInsensitiveOption);
    QString name = charset.match(contentType).captured(1);
    if (name.isEmpty())
        name = charset.match(QString::fromLatin1(html.left(4096))).captured(1);
    QStringDecoder decoder(name.isEmpty() ? "UTF-8" : name.toLatin1().constData());
    if (!decoder.isValid())
        decoder = QStringDecoder(name.compare("windows-1252", Qt::CaseInsensitive) == 0 || name.startsWith("iso-8859", Qt::CaseInsensitive) ? QStringDecoder::Latin1
                                                                                                                                           : QStringDecoder::Utf8);
    QString text = decoder.decode(html);
    // The Planalto pages don't say their charset, and aren't in UTF-8.
    if (decoder.hasError()) {
        QStringDecoder western("windows-1252");
        if (!western.isValid())
            western = QStringDecoder(QStringDecoder::Latin1);
        text = western.decode(html);
    }
    static const QRegularExpression gone(R"(<(strike|s|del|script|style|nav|header|footer|noscript|svg|form)\b[^>]*>.*?</\1\s*>)",
                                         QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression pictures(R"(<(?:img|iframe|object|link|input)\b[^>]*>)", QRegularExpression::CaseInsensitiveOption);
    text.remove(gone);
    text.remove(pictures);
    text = QTextDocumentFragment::fromHtml(text).toPlainText();
    text.replace(QChar::Nbsp, ' ');
    static const QRegularExpression blank(R"(\n\s*\n\s*\n+)");
    return text.replace(blank, "\n\n").trimmed();
}

void Fetcher::get(const QUrl &url) {
    cancel();
    if (!allowed(url))
        return emit failed(tr("Only official sites are downloaded. Open the page yourself and attach its text or its PDF."));
    m_left = 2;
    m_url = url;
    send(url);
}

void Fetcher::send(const QUrl &url) {
    QNetworkRequest request(url);
    // Some official sites refuse a client that doesn't say Mozilla.
    request.setRawHeader("User-Agent", "Mozilla/5.0 (compatible; Omastudy/0.1)");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::UserVerifiedRedirectPolicy);
    request.setMaximumRedirectsAllowed(5);
    request.setTransferTimeout(30000);
    QNetworkReply *reply = m_network.get(request);
    m_reply = reply;
    connect(reply, &QNetworkReply::redirected, reply, [reply](const QUrl &to) {
        if (allowed(reply->url().resolved(to)))
            emit reply->redirectAllowed();
        else
            reply->abort();
    });
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 got, qint64 total) {
        if (got > MaxBytes || total > MaxBytes)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply != m_reply)
            return;
        m_reply = nullptr;
        // The government's sites drop a request now and then.
        static const QList<QNetworkReply::NetworkError> passing{QNetworkReply::HostNotFoundError, QNetworkReply::TimeoutError, QNetworkReply::RemoteHostClosedError, QNetworkReply::ConnectionRefusedError,
                                                                QNetworkReply::TemporaryNetworkFailureError, QNetworkReply::ServiceUnavailableError, QNetworkReply::UnknownNetworkError};
        if (passing.contains(reply->error()) && m_left-- > 0)
            return m_again.start(2000);
        if (reply->error() != QNetworkReply::NoError)
            return emit failed(tr("The page couldn't be downloaded: %1").arg(reply->errorString()));
        emit fetched(reply->url(), reply->readAll(), reply->header(QNetworkRequest::ContentTypeHeader).toString());
    });
}

void Fetcher::cancel() {
    m_again.stop();
    if (QNetworkReply *reply = m_reply) {
        m_reply = nullptr;
        reply->abort();
    }
}
