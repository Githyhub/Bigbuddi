#pragma once

#include <QAbstractListModel>
#include <QFile>
#include <QStringList>
#include <QTimer>

// UI updates run in batches on the Qt thread; SDK writers only write to a file.
class BackendConsole : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString logPath READ logPath CONSTANT)
    Q_PROPERTY(bool capturing READ capturing CONSTANT)
public:
    enum Role { LineRole = Qt::UserRole + 1, ColorRole };
    explicit BackendConsole(const QString &path, QObject *parent = nullptr);
    ~BackendConsole() override;
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    QString logPath() const { return m_path; }
    bool capturing() const { return m_capturing; }
    static QString redact(QString line);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void copyAll();
    Q_INVOKABLE void showWindow() { emit showRequested(); }
    void drain();
signals:
    void batchAppended();
    void showRequested();
private:
    void append(QStringList lines);
    QString m_path;
    QFile m_reader;
    QTimer m_timer;
    QByteArray m_partial;
    QStringList m_lines;
    bool m_capturing = false;
    bool m_discardLongLine = false;
    int m_originalOut = -1;
    int m_originalError = -1;
};
