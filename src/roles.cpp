#include "roles.h"

#include <cmath>

namespace {

double linear(int value) {
    const double v = value / 255.0;
    return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4);
}

double luminance(const QColor &c) {
    return .2126 * linear(c.red()) + .7152 * linear(c.green()) + .0722 * linear(c.blue());
}

QColor mix(const QColor &a, const QColor &b, double t) {
    auto channel = [t](int x, int y) { return int(std::lround(x + (y - x) * t)); };
    return QColor(channel(a.red(), b.red()), channel(a.green(), b.green()), channel(a.blue(), b.blue()));
}

double worst(const QColor &color, const QList<QColor> &grounds) {
    double least = 21;
    for (const QColor &ground : grounds)
        least = std::min(least, Roles::contrast(color, ground));
    return least;
}

QColor ensure(const QColor &color, const QList<QColor> &grounds, double goal) {
    const QColor white(255, 255, 255), black(0, 0, 0);
    const QColor pole = worst(white, grounds) >= worst(black, grounds) ? white : black;
    for (int i = 0; i <= 50; ++i) {
        const QColor tried = mix(color, pole, i / 50.0);
        if (worst(tried, grounds) >= goal)
            return tried;
    }
    return pole;
}

} // namespace

double Roles::contrast(const QColor &a, const QColor &b) {
    const double x = luminance(a), y = luminance(b);
    return (std::max(x, y) + .05) / (std::min(x, y) + .05);
}

double Roles::distance(const QColor &a, const QColor &b) {
    struct Lab {
        double l, a, b;
    };
    auto lab = [](const QColor &c) {
        const double r = linear(c.red()), g = linear(c.green()), b = linear(c.blue());
        const double l = std::cbrt(.4122214708 * r + .5363325363 * g + .0514459929 * b);
        const double m = std::cbrt(.2119034982 * r + .6806995451 * g + .1073969566 * b);
        const double s = std::cbrt(.0883024619 * r + .2817188376 * g + .6299787005 * b);
        return Lab{.2104542553 * l + .7936177850 * m - .0040720468 * s, 1.9779984951 * l - 2.4285922050 * m + .4505937099 * s,
                   .0259040371 * l + .7827717662 * m - .8086757660 * s};
    };
    const Lab x = lab(a), y = lab(b);
    return std::sqrt((x.l - y.l) * (x.l - y.l) + (x.a - y.a) * (x.a - y.a) + (x.b - y.b) * (x.b - y.b));
}

Roles::Roles(const Theme *theme, QObject *parent) : QObject(parent), m_theme(theme) {
    connect(theme, &Theme::changed, this, &Roles::update);
    update();
}

void Roles::update() {
    const QVariantMap colors = m_theme->colors();
    const QColor black(0, 0, 0), white(255, 255, 255), foreground = m_theme->foreground(), accent = m_theme->accent();
    auto color = [&](const QString &name) {
        const QColor found = colors.value(name).value<QColor>();
        return found.isValid() ? found : foreground;
    };
    m_background = m_theme->background();
    const QColor dark = colors.value("dark_background").value<QColor>();
    m_surface = dark.isValid() ? dark : mix(m_background, black, .2);
    m_card = mix(m_background, foreground, .08);
    m_current = mix(m_background, accent, .14);
    const QList<QColor> grounds{m_background, m_surface, m_card, m_current};
    m_text = ensure(foreground, grounds, 7);
    m_textMuted = ensure(color("muted"), grounds, 4.5);
    m_accent = ensure(accent, grounds, 4.5);
    m_onAccent = contrast(m_background, m_accent) >= 4.5 ? m_background
                 : contrast(white, m_accent) >= contrast(black, m_accent) ? white
                                                                          : black;
    m_control = ensure(color("muted"), grounds, 3);
    m_border = m_track = mix(m_background, foreground, .14);
    m_success = ensure(color("green"), grounds, 4.5);
    m_danger = ensure(color("red"), grounds, 4.5);
    m_warning = ensure(color("yellow"), grounds, 4.5);

    QList<QColor> chosen;
    auto kind = [&](const QStringList &candidates) {
        for (const QString &name : candidates) {
            const QColor tried = ensure(name == "accent" ? accent : color(name), grounds, 4.5);
            const bool apart = std::all_of(chosen.begin(), chosen.end(), [&](const QColor &c) { return distance(c, tried) >= .06; });
            if (apart) {
                chosen << tried;
                return tried;
            }
        }
        return m_text;
    };
    m_kindTheory = kind({"blue", "accent", "cyan"});
    m_kindQuestions = kind({"green", "cyan", "blue"});
    m_kindReview = kind({"yellow", "red", "magenta"});
    m_kindMock = kind({"magenta", "cyan", "red"});

    m_heat = {m_track};
    for (double t : {.30, .53, .76, 1.0})
        m_heat << mix(m_track, m_accent, t);
    emit changed();
}
