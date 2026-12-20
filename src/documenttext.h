#pragma once

#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

// The text of a PDF as pdftotext gives it, plain and laid out, and the search
// that proves a quote is really in it.
class DocumentText {
public:
    struct Place {
        int start = -1, end = -1;  // in the text searched, end excluded
        int pageStart = 0, pageEnd = 0;
        bool layout = false;       // found only in the laid out text
        bool found() const { return start >= 0; }
    };
    struct Gap {
        QString text;
        int page = 0;
    };

    DocumentText() = default;
    // Pages are separated by form feeds, as pdftotext writes them.
    DocumentText(const QString &raw, const QString &layout);

    int pageCount() const { return m_pages.size(); }
    // Empty when the text can be used; otherwise "scanned" or "garbled".
    QString trouble() const;
    // Every page under its number, and the pages with tables twice: the plain
    // text shuffles their cells.
    QString forAgent(const QSet<int> &only = {}) const;  // the pages named, or all
    // Runs of pages that fit in so many characters each, one page shared
    // between a run and the next.
    QList<QSet<int>> blocks(int characters) const;

    // The same characters in the same order, whatever the case, the spaces and
    // the line breaks. Nothing approximate: that would let a "not" slip by.
    // Of several places, the one closest to the page named, not before `from`.
    Place find(const QString &quote, int page = 0, int from = 0) const;
    // What the plain text has between two places, without page numbers.
    Gap between(int start, int end) const;

    static QString normalized(const QString &text);

private:
    struct Index {
        QString text;        // normalized, all pages joined
        QList<int> page;     // of each character
        QList<int> source;   // where it is in the joined original
        QString original;
    };
    static Index index(const QStringList &pages);
    static Place search(const Index &where, const QString &wanted, int page, int from);

    QStringList m_pages, m_layoutPages;
    Index m_raw, m_layout;
};
