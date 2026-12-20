#pragma once

#include <QJsonObject>
#include <QString>

// How one essay of the exam is marked: what the syllabus says, as it was read,
// or the app's own standard where it says nothing (I40).
struct EssayRule {
    QString genre, theme;
    int lines = 30, minutes = 0;
    double points = 100;
    double factor = 0;       // each mistake costs factor / lines written, or factor alone
    bool perLine = true;
    bool standard = false;   // the loss for mistakes is the app's

    static EssayRule read(const QString &json);
    double loss(int mistakes, int lines) const;

    static int linesOf(const QString &body);  // at 70 characters a line, as on paper
};
