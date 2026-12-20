#pragma once

#include <QColor>
#include <QObject>

#include "theme.h"

// What each color is for, worked out from the theme so that text and controls
// can always be read: a color the theme gives is mixed with black or white
// only as far as its contrast demands (ux.md, section 8).
class Roles : public QObject {
    Q_OBJECT
#define OMASTUDY_ROLE(name) \
    Q_PROPERTY(QColor name READ name NOTIFY changed) \
public: \
    QColor name() const { return m_##name; } \
private: \
    QColor m_##name;

    OMASTUDY_ROLE(background)
    OMASTUDY_ROLE(surface)
    OMASTUDY_ROLE(card)
    OMASTUDY_ROLE(current)
    OMASTUDY_ROLE(text)
    OMASTUDY_ROLE(textMuted)
    OMASTUDY_ROLE(accent)
    OMASTUDY_ROLE(onAccent)
    OMASTUDY_ROLE(control)
    OMASTUDY_ROLE(border)
    OMASTUDY_ROLE(track)
    OMASTUDY_ROLE(success)
    OMASTUDY_ROLE(danger)
    OMASTUDY_ROLE(warning)
    OMASTUDY_ROLE(kindTheory)
    OMASTUDY_ROLE(kindQuestions)
    OMASTUDY_ROLE(kindReview)
    OMASTUDY_ROLE(kindMock)
#undef OMASTUDY_ROLE
    Q_PROPERTY(QList<QColor> heat READ heat NOTIFY changed)

public:
    explicit Roles(const Theme *theme, QObject *parent = nullptr);

    QList<QColor> heat() const { return m_heat; }
    static double contrast(const QColor &a, const QColor &b);
    static double distance(const QColor &a, const QColor &b);  // in OKLab

signals:
    void changed();

private:
    void update();

    const Theme *m_theme;
    QList<QColor> m_heat;
};
