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

private slots:
    void handleResponse(uint response, const QVariantMap &results);

private:
    bool listenTo(const QString &path);
    void clearPending();
    void closePending();

    QString m_pendingPath;
    // Bumped per request, so a late reply for a replaced one is ignored.
    int m_generation = 0;
    QDBusPendingCallWatcher *m_watcher = nullptr;
};
