/// @file
#pragma once

#include <QDebug>
#include <QObject>
#include <QString>

/// @brief Представляет состояние сети в QML. Все три свойства обновляются в GUI одним уведомлением.
class ConnectionStatus : public QObject
{
    Q_OBJECT

    /// @brief Готовность обмена с другим экземпляром.
    Q_PROPERTY(bool online READ online NOTIFY changed)
    /// @brief Краткое описание текущего этапа подключения.
    Q_PROPERTY(QString text READ text NOTIFY changed)
    /// @brief Причина последнего отказа для строки состояния.
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    /// @brief Учитывает завершение синхронизации, когда партнёр поддерживает снимки.
    bool online() const { return m_online; }

    /// @brief Возвращает подпись, пригодную для вывода как обычный текст.
    QString text() const { return m_text; }

    /// @brief Возвращает пустую строку, если ошибки нет.
    QString error() const { return m_error; }

    /// @brief Принимает состояние через очередь. Повторы не инициируют повторную привязку QML.
    void update(bool online, const QString& text, const QString& error)
    {
        if (m_online == online && m_text == text && m_error == error)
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
    /// @brief Все связанные свойства уже содержат согласованный набор значений.
    void changed();

private:
    /// @brief Признак готовности, полученный от NetworkWorker.
    bool m_online = false;

    /// @brief До первого сигнала показывает запуск сети.
    QString m_text = QStringLiteral("Запуск сети");

    /// @brief Диагностика последнего перехода.
    QString m_error;
};