#pragma once

#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QVector>
#include <QWindow>

class ContactsProxyModel;

class ContactsXmlExporter : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    struct Row
    {
        int number;
        QString country;
        QString name;
        QString phone;
    };
    using Rows = QVector<Row>;

    explicit ContactsXmlExporter(const ContactsProxyModel& model, QObject* parent = nullptr);
    ~ContactsXmlExporter() override;

    bool busy() const { return m_busy; }
    Q_INVOKABLE void chooseFile(QWindow* owner);

    Rows snapshot() const;
    static QString writeFile(const QString& path, const Rows& rows);

signals:
    void busyChanged();
    void saved(QString path, int count);
    void failed(QString message);

private:
    void setBusy(bool value);

    const ContactsProxyModel& m_model;
    QFutureWatcher<QString> m_watcher;
    QString m_path;
    int m_count = 0;
    bool m_busy = false;
};
