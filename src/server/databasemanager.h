/// @file
#pragma once

#include <QSqlDatabase>

/// @brief Владеет именованным соединением QSQLITE в потоке интерфейса.
/// @warning Все копии дескриптора и запросы должны быть уничтожены до менеджера.
class DatabaseManager
{
public:
    /// @brief Выделяет отдельное имя подключения, в том числе для параллельных тестовых баз.
    DatabaseManager();
    /// @brief Закрывает соединение и удаляет имя из реестра Qt после освобождения дескриптора.
    ~DatabaseManager();

    /// @brief Открывает базу и создаёт совместимую таблицу contacts при первом запуске.
    /// @param path Путь для записи либо :memory: для изолированной базы.
    /// @return Пустая строка при успехе, иначе диагностика драйвера или схемы.
    QString open(const QString& path);

    /// @brief Предоставляет заимствованный дескриптор для запросов в том же потоке.
    const QSqlDatabase& database() const { return m_database; }

private:
    Q_DISABLE_COPY(DatabaseManager)

    /// @brief Последняя принадлежащая менеджеру ссылка на соединение.
    QSqlDatabase m_database;
};