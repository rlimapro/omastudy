#pragma once

#include <QColor>
#include <QPdfDocument>
#include <QQuickPaintedItem>
#include <QVariantList>

// One page of a PDF, drawn at the width it is given, with what is marked on
// it and what is being selected.
class PdfPage : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QObject *document READ document WRITE setDocument NOTIFY changed)
    Q_PROPERTY(int page READ page WRITE setPage NOTIFY changed)
    Q_PROPERTY(QVariantList marks READ marks WRITE setMarks NOTIFY changed)  // { start, end }
    Q_PROPERTY(QString selected READ selected NOTIFY selectionChanged)

public:
    explicit PdfPage(QQuickItem *parent = nullptr);

    QObject *document() const { return m_document; }
    void setDocument(QObject *document);
    int page() const { return m_page; }
    void setPage(int page);
    QVariantList marks() const { return m_marks; }
    void setMarks(const QVariantList &marks);
    QString selected() const { return m_text; }

    Q_INVOKABLE void select(qreal x1, qreal y1, qreal x2, qreal y2);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QVariantMap selection() const;  // { text, start, end }
    Q_INVOKABLE int markAt(qreal x, qreal y) const;  // its id, or 0

    void paint(QPainter *painter) override;

signals:
    void changed();
    void selectionChanged();

private:
    void touch();
    // Qt only selects between two points right on a letter; a hand isn't so exact.
    QPointF snapped(const QPointF &at);
    QList<QRectF> m_letters;
    int m_lettersOf = -1;
    QPdfDocument *m_document = nullptr;
    int m_page = 0, m_start = -1, m_end = -1;
    QVariantList m_marks;
    QList<QPolygonF> m_selection;
    QString m_text;
    QImage m_image;
};
