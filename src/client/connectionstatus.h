#pragma once

#include <QObject>
#include <QDebug>
#include <QString>

class ConnectionStatus : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool online READ online NOTIFY changed)
    Q_PROPERTY(QString text READ text NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    bool online() const
    {
        return m_online;
    }

    QString text() const
    {
        return m_text;
    }

    QString error() const
    {
        return m_error;
    }

    void update(
        bool online,
        const QString& text,
        const QString& error)
    {
        if (m_online == online &&
            m_text == text &&
            m_error == error)
        {
            return;
        }

        m_online = online;
        m_text = text;
        m_error = error;

        qInfo().noquote() << "TCP" << text << error;

        emit changed();
    }

signals:
    void changed();

private:
    bool m_online = false;

    QString m_text = QStringLiteral("Запуск сети");

    QString m_error;
};