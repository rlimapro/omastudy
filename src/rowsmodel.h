#pragma once

#include <QAbstractListModel>
#include <QVariantMap>

// A list of maps, each with a "key". A change that keeps the keys updates rows
// in place, so a list keeps its place on screen.
class RowsModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    // Read beside at(), so that a binding follows what the row holds.
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)

public:
    using QAbstractListModel::QAbstractListModel;

    int revision() const { return m_revision; }
    int count() const { return m_rows.size(); }
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_rows.size(); }
    QVariant data(const QModelIndex &index, int role) const override {
        return role == Qt::UserRole && index.isValid() && index.row() < m_rows.size() ? m_rows[index.row()] : QVariant();
    }
    QHash<int, QByteArray> roleNames() const override { return {{Qt::UserRole, "row"}}; }

    Q_INVOKABLE QVariantMap at(int index) const { return m_rows.value(index); }
    Q_INVOKABLE int indexOf(const QString &key) const {
        for (int i = 0; i < m_rows.size(); ++i)
            if (m_rows[i]["key"].toString() == key)
                return i;
        return -1;
    }
    const QList<QVariantMap> &rows() const { return m_rows; }

    void setRows(const QList<QVariantMap> &rows) {
        bool same = rows.size() == m_rows.size();
        for (int i = 0; same && i < rows.size(); ++i)
            same = rows[i]["key"] == m_rows[i]["key"];
        if (!same) {
            beginResetModel();
            m_rows = rows;
            endResetModel();
            emit countChanged();
            touch();
            return;
        }
        bool differs = false;
        for (int i = 0; i < rows.size(); ++i)
            if (rows[i] != m_rows[i]) {
                differs = true;
                m_rows[i] = rows[i];
                emit dataChanged(index(i), index(i));
            }
        if (differs)
            touch();
    }

signals:
    void countChanged();
    void revisionChanged();

private:
    void touch() {
        ++m_revision;
        emit revisionChanged();
    }
    int m_revision = 0;
    QList<QVariantMap> m_rows;
};
