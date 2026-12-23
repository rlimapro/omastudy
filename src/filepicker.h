#pragma once

#include <QObject>

// The seam between the app and the desktop's file dialog, so tests can answer
// for it.
class FilePicker : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;
    virtual void openPdf() = 0;
    // A folder, with the dialog's title; the answer comes as folderSelected.
    virtual void openFolder(const QString &title) = 0;

signals:
    void selected(const QString &path);
    void folderSelected(const QString &path);
    void failed(const QString &message);
};
