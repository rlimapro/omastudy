#pragma once

#include "filepicker.h"

#include <QVariantMap>

class QDBusPendingCallWatcher;

// The desktop's own dialog, through xdg-desktop-portal. After Omacut's
// src/portalfilepicker.cpp, Copyright (c) 2026 David Heinemeier Hansson, MIT.
class PortalFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);
    ~PortalFilePicker() override;

    void openPdf() override;
    void openFolder(const QString &title) override;

private slots:
    void handleResponse(uint response, const QVariantMap &results);

private:
    void request(const QString &title, bool folder);
    bool listenTo(const QString &path);
    void clearPending();
    void closePending();

    QString m_pendingPath;
    bool m_folder = false;  // what the pending request is for
    // Bumped per request, so a late reply for a replaced one is ignored.
    int m_generation = 0;
    QDBusPendingCallWatcher *m_watcher = nullptr;
};
