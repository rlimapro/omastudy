#include "pdfpage.h"

#include <QPainter>
#include <QPdfSelection>
#include <QQuickWindow>

PdfPage::PdfPage(QQuickItem *parent) : QQuickPaintedItem(parent) {
    connect(this, &QQuickItem::widthChanged, this, &PdfPage::touch);
    connect(this, &PdfPage::changed, this, &PdfPage::touch);
}

void PdfPage::touch() {
    const QSizeF size = m_document ? m_document->pagePointSize(m_page) : QSizeF();
    setImplicitHeight(size.width() > 0 ? width() * size.height() / size.width() : 0);
    m_image = {};
    m_lettersOf = -1;
    update();
}

QPointF PdfPage::snapped(const QPointF &at) {
    if (m_lettersOf != m_page) {
        m_letters.clear();
        for (const QPolygonF &shape : m_document->getAllText(m_page).bounds())
            m_letters << shape.boundingRect();
        m_lettersOf = m_page;
    }
    QPointF best = at;
    double least = -1;
    for (const QRectF &letter : std::as_const(m_letters)) {
        const double dx = qMax(0., qMax(letter.left() - at.x(), at.x() - letter.right())), dy = qMax(0., qMax(letter.top() - at.y(), at.y() - letter.bottom()));
        const double far = dx + 8 * dy;  // the same line, before the nearest letter
        if (least < 0 || far < least) {
            least = far;
            // Which half of the letter it is tells whether the letter is in.
            best = QPointF(qBound(letter.left() + letter.width() * .1, at.x(), letter.right() - letter.width() * .1), letter.center().y());
        }
    }
    return best;
}

void PdfPage::setDocument(QObject *document) {
    auto *pdf = qobject_cast<QPdfDocument *>(document);
    if (pdf == m_document)
        return;
    if (m_document)
        m_document->disconnect(this);
    m_document = pdf;
    if (m_document) {
        connect(m_document, &QPdfDocument::statusChanged, this, &PdfPage::touch);
        connect(m_document, &QObject::destroyed, this, [this] { m_document = nullptr; });
    }
    emit changed();
}

void PdfPage::setPage(int page) {
    if (page == m_page)
        return;
    m_page = page;
    clear();
    emit changed();
}

void PdfPage::setMarks(const QVariantList &marks) {
    if (marks == m_marks)
        return;
    m_marks = marks;
    update();
}

void PdfPage::select(qreal x1, qreal y1, qreal x2, qreal y2) {
    const QSizeF size = m_document ? m_document->pagePointSize(m_page) : QSizeF();
    if (size.width() <= 0 || width() <= 0)
        return;
    const qreal scale = size.width() / width();
    const QPdfSelection found = m_document->getSelection(m_page, snapped(QPointF(x1, y1) * scale), snapped(QPointF(x2, y2) * scale));
    if (!found.isValid() || found.text().trimmed().isEmpty())
        return clear();
    m_selection = found.bounds();
    m_text = found.text();
    m_start = found.startIndex();
    m_end = found.endIndex();
    update();
    emit selectionChanged();
}

void PdfPage::clear() {
    if (m_text.isEmpty())
        return;
    m_selection.clear();
    m_text.clear();
    m_start = m_end = -1;
    update();
    emit selectionChanged();
}

QVariantMap PdfPage::selection() const { return {{"text", m_text.simplified()}, {"start", m_start}, {"end", m_end}}; }

int PdfPage::markAt(qreal x, qreal y) const {
    const QSizeF size = m_document ? m_document->pagePointSize(m_page) : QSizeF();
    if (size.width() <= 0 || width() <= 0)
        return 0;
    const QPointF at = QPointF(x, y) * size.width() / width();
    for (const QVariant &value : m_marks) {
        const QVariantMap mark = value.toMap();
        for (const QPolygonF &shape : m_document->getSelectionAtIndex(m_page, mark["start"].toInt(), mark["end"].toInt() - mark["start"].toInt()).bounds())
            if (shape.boundingRect().contains(at))
                return mark["id"].toInt();
    }
    return 0;
}

void PdfPage::paint(QPainter *painter) {
    if (!m_document || m_document->status() != QPdfDocument::Status::Ready || width() < 1)
        return;
    const qreal ratio = window() ? window()->effectiveDevicePixelRatio() : 1;
    const QSize wanted(qRound(width() * ratio), qRound(height() * ratio));
    if (m_image.size() != wanted)
        m_image = m_document->render(m_page, wanted);
    const QRectF area(0, 0, width(), height());
    painter->fillRect(area, Qt::white);
    painter->drawImage(area, m_image);
    const qreal scale = width() / m_document->pagePointSize(m_page).width();
    painter->setPen(Qt::NoPen);
    painter->scale(scale, scale);
    painter->setCompositionMode(QPainter::CompositionMode_Multiply);
    painter->setBrush(QColor("#ffe48a"));
    for (const QVariant &value : std::as_const(m_marks)) {
        const QVariantMap mark = value.toMap();
        for (const QPolygonF &shape : m_document->getSelectionAtIndex(m_page, mark["start"].toInt(), mark["end"].toInt() - mark["start"].toInt()).bounds())
            painter->drawPolygon(shape);
    }
    painter->setBrush(QColor("#a9c8f5"));
    for (const QPolygonF &shape : std::as_const(m_selection))
        painter->drawPolygon(shape);
}
