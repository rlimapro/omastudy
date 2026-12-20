#include "documenttext.h"

#include <QRegularExpression>

namespace {

QStringList pagesOf(const QString &text) {
    QStringList pages = text.split('\f');
    if (!pages.isEmpty() && pages.last().trimmed().isEmpty())
        pages.removeLast();
    return pages;
}

// What a character counts as in a comparison: nothing, for spaces and hyphens,
// which come and go with the line breaks.
QString plain(QChar c) {
    if (c.isSpace() || c == QChar::SoftHyphen || c.category() == QChar::Other_Format || c.category() == QChar::Other_Control)
        return {};
    if (c.category() == QChar::Punctuation_Dash || c == QChar(0x2212))
        return {};
    switch (c.unicode()) {
    case 0x2018: case 0x2019: case 0x201A: case 0x2032: case 0x00B4: case '`': return "'";
    case 0x201C: case 0x201D: case 0x201E: case 0x2033: case 0x00AB: case 0x00BB: return "\"";
    }
    return QString(c).normalized(QString::NormalizationForm_KC).toCaseFolded().remove(' ');
}

// The number printed at the head or the foot of a page cuts sentences in two.
QString withoutFolio(const QString &page) {
    static const QRegularExpression folio(R"(^\s*(?:p[áa]gina\s+)?[-–]?\s*\d{1,4}\s*(?:(?:de|/)\s*\d{1,4})?\s*[-–]?\s*$)",
                                          QRegularExpression::CaseInsensitiveOption);
    QStringList lines = page.split('\n');
    auto blank = [&](int i) {
        if (folio.match(lines[i]).hasMatch())
            lines[i].fill(' ');
    };
    int first = 0, last = lines.size() - 1;
    while (first < lines.size() && lines[first].trimmed().isEmpty())
        ++first;
    while (last > first && lines[last].trimmed().isEmpty())
        --last;
    if (last > first) {
        blank(first);
        blank(last);
    }
    return lines.join('\n');
}

} // namespace

DocumentText::DocumentText(const QString &raw, const QString &layout)
    : m_pages(pagesOf(raw)), m_layoutPages(pagesOf(layout)), m_raw(index(m_pages)), m_layout(index(m_layoutPages)) {}

QString DocumentText::normalized(const QString &text) {
    QString out;
    for (const QChar c : text.normalized(QString::NormalizationForm_C))
        out += plain(c);
    return out;
}

DocumentText::Index DocumentText::index(const QStringList &pages) {
    Index out;
    for (int p = 0; p < pages.size(); ++p) {
        const QString page = withoutFolio(pages[p].normalized(QString::NormalizationForm_C)) + '\n';
        for (int i = 0; i < page.size(); ++i) {
            const QString kept = plain(page[i]);
            for (const QChar c : kept) {
                out.text += c;
                out.page << p + 1;
                out.source << out.original.size() + i;
            }
        }
        out.original += page;
    }
    return out;
}

QString DocumentText::trouble() const {
    int letters = 0, odd = 0, empty = 0;
    for (const QString &page : m_pages) {
        int here = 0;
        for (const QChar c : page) {
            here += !c.isSpace();
            odd += c == QChar::ReplacementCharacter || c.category() == QChar::Other_PrivateUse;
        }
        letters += here;
        empty += here < 50;
    }
    if (m_pages.isEmpty() || letters < 200)
        return "scanned";
    // One short page is a page pasted by hand, not a scan.
    if (m_pages.size() > 1 && (letters / m_pages.size() < 200 || empty * 5 > m_pages.size()))
        return "scanned";
    return odd * 100 > letters ? "garbled" : QString();
}

QList<QSet<int>> DocumentText::blocks(int characters) const {
    QList<QSet<int>> out{{}};
    int used = 0;
    for (int page = 1; page <= m_pages.size(); ++page) {
        const int size = forAgent({page}).size();
        if (used + size > characters && !out.last().isEmpty()) {
            out << QSet<int>{page - 1};
            used = forAgent({page - 1}).size();
        }
        out.last() << page;
        used += size;
    }
    return out;
}

QString DocumentText::forAgent(const QSet<int> &only) const {
    static const QRegularExpression hole(R"(\S {4,}(?=\S))");
    QString out;
    for (int p = 0; p < m_pages.size(); ++p) {
        if (m_pages[p].trimmed().isEmpty() || (!only.isEmpty() && !only.contains(p + 1)))
            continue;
        out += QString("[[PÁGINA %1]]\n").arg(p + 1) + m_pages[p] + '\n';
        int columns = 0;
        const QString table = m_layoutPages.value(p);
        for (const QString &line : table.split('\n'))
            columns += hole.match(line).hasMatch();
        if (columns >= 5)
            out += QString("[[PÁGINA %1, TABELA]]\n").arg(p + 1) + table + '\n';
    }
    return out;
}

DocumentText::Place DocumentText::search(const Index &where, const QString &wanted, int page, int from) {
    Place best;
    for (int at = where.text.indexOf(wanted, from); at >= 0; at = where.text.indexOf(wanted, at + 1)) {
        if (best.found() && qAbs(where.page[at] - page) >= qAbs(best.pageStart - page))
            continue;
        best.start = at;
        best.end = at + wanted.size();
        best.pageStart = where.page[at];
        best.pageEnd = where.page[best.end - 1];
    }
    return best;
}

DocumentText::Place DocumentText::find(const QString &quote, int page, int from) const {
    const QString wanted = normalized(quote);
    if (wanted.isEmpty())
        return {};
    Place place = search(m_raw, wanted, page, from);
    if (!place.found() && from == 0) {
        place = search(m_layout, wanted, page, 0);
        place.layout = place.found();
    }
    return place;
}

DocumentText::Gap DocumentText::between(int start, int end) const {
    if (start < 0 || end > m_raw.text.size() || start >= end)
        return {};
    const int from = m_raw.source[start], to = m_raw.source[end - 1] + 1;
    return {m_raw.original.mid(from, to - from).simplified(), m_raw.page[start]};
}
