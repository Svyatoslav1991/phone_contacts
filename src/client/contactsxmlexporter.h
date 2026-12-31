/// @file
#pragma once

#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QVector>
#include <QWindow>

class ContactsProxyModel;

/// @brief Экспортирует видимые строки из GUI в фоновую задачу без передачи модели между потоками.
/// Снимок создаётся до диалога, чтобы синхронизация во время выбора пути не меняла результат.
class ContactsXmlExporter : public QObject
{
    Q_OBJECT
    /// @brief Признак открытого диалога или выполняющейся записи.
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    /// @brief Самодостаточные значения одной строки на момент экспорта.
    struct Row
    {
        /// @brief Исходный номер с возможными пропусками после фильтрации.
        int number;
        /// @brief Отображаемое название страны вместо числового кода.
        QString country;
        /// @brief Видимое имя с суффиксом при совпадении ключей.
        QString name;
        /// @brief Номер с сохранённым форматированием.
        QString phone;
    };
    /// @brief Упорядоченная копия, безопасная для чтения рабочим потоком.
    using Rows = QVector<Row>;

    /// @brief Заимствует прокси-модель, которая должна пережить экспортёр.
    explicit ContactsXmlExporter(const ContactsProxyModel& model, QObject* parent = nullptr);
    /// @brief Дожидается завершения фоновой записи перед выходом.
    ~ContactsXmlExporter() override;

    /// @brief Позволяет заблокировать повторный экспорт на время операции.
    bool busy() const { return m_busy; }
    /// @brief Открывает диалог с владельцем owner, затем передаёт копию в QtConcurrent. Отмена не
    /// является ошибкой.
    Q_INVOKABLE void chooseFile(QWindow* owner);

    /// @brief Читает DisplayRole всех строк после фильтрации в потоке модели.
    Rows snapshot() const;
    /// @brief Создаёт XML 1.0 с атомарной заменой через QSaveFile.
    /// @param path Путь к обычному файлу .xml.
    /// @param rows Снимок, не зависящий от текущего фильтра.
    /// @return Пустая строка при успехе либо причина отмены записи.
    static QString writeFile(const QString& path, const Rows& rows);

signals:
    /// @brief Доступность кнопки экспорта изменилась.
    void busyChanged();
    /// @brief Передаёт путь и число строк после успешной замены файла.
    void saved(QString path, int count);
    /// @brief Передаёт причину ошибки записи без сообщения об успехе.
    void failed(QString message);

private:
    /// @brief Уведомляет привязки только при переходе между состояниями.
    void setBusy(bool value);

    /// @brief Источник снимка, используется исключительно в GUI.
    const ContactsProxyModel& m_model;
    /// @brief Доставляет результат фоновой задачи в GUI-поток.
    QFutureWatcher<QString> m_watcher;
    /// @brief Путь, подтверждённый в диалоге текущей операции.
    QString m_path;
    /// @brief Размер снимка до запуска задачи.
    int m_count = 0;
    /// @brief Запрет параллельных диалогов и записей.
    bool m_busy = false;
};
