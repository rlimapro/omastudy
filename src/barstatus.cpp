#include "barstatus.h"

#include "backend.h"
#include "studytimer.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

BarStatus::BarStatus(Backend *backend, const QString &path, QObject *parent) : QObject(parent), m_backend(backend), m_path(path) {
    m_soon.setSingleShot(true);
    m_soon.setInterval(150);
    connect(&m_soon, &QTimer::timeout, this, [this] { write(); });
    m_beat.setInterval(60000);
    connect(&m_beat, &QTimer::timeout, this, [this] { write(); });
    m_beat.start();
    for (auto signal : {&Backend::changed, &Backend::sessionChanged})
        connect(backend, signal, &m_soon, qOverload<>(&QTimer::start));
    connect(backend->timer(), &StudyTimer::changed, &m_soon, qOverload<>(&QTimer::start));
    m_soon.start();
}

QString BarStatus::standardPath() {
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    return folder.isEmpty() ? QString() : folder + "/omastudy-bar.json";
}

void BarStatus::write(bool open) {
    if (m_path.isEmpty())
        return;
    StudyTimer *timer = m_backend->timer();
    QJsonObject out{{"version", 1}, {"open", open}, {"at", QDateTime::currentMSecsSinceEpoch()}};
    if (open) {
        const QVariantMap today = m_backend->today();
        out["done"] = today["done"].toInt();
        out["planned"] = today["planned"].toInt();
        if (timer->active() || timer->resting()) {
            const QVariantMap task = m_backend->sessionTask();
            // A countdown in Pomodoro, a stopwatch otherwise; the widget moves it on.
            out["session"] = QJsonObject{{"title", task["title"].toString()}, {"subject", task["subject"].toString()}, {"kind", task["kindName"].toString()},
                                         {"phase", timer->phaseName()}, {"paused", timer->paused()}, {"running", timer->running() || timer->resting()},
                                         {"down", timer->pomodoro()}, {"secs", timer->shownSecs()}, {"focus", timer->focusNumber()}, {"of", timer->target()}};
        }
        const RowsModel *rows = m_backend->todayRows();
        for (int i = 0; i < rows->count(); ++i) {
            const QVariantMap row = rows->at(i);
            if (row["done"].toBool() || (row["task"].toInt() && row["task"].toInt() == timer->taskId()))
                continue;
            out["next"] = QJsonObject{{"title", row["title"].toString()}, {"kind", row["kindName"].toString()}, {"detail", row["detail"].toString().section(". ", 0, 0)}};
            break;
        }
    }
    QDir().mkpath(QFileInfo(m_path).path());
    QSaveFile file(m_path);
    file.setDirectWriteFallback(false);
    if (file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(out).toJson(QJsonDocument::Compact)) >= 0)
        file.commit();
}
