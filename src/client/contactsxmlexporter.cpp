#include "contactsxmlexporter.h"
#include "contactsproxymodel.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QPointer>
#include <QSaveFile>
#include <QStandardPaths>
#include <QXmlStreamWriter>
#include <QtConcurrent/QtConcurrentRun>
#include <utility>

namespace
{
// XML 1.0 разрешает из управляющих символов только TAB, LF и CR.
// Проверяем также пары UTF-16 одинаково в Qt 5 и Qt 6.
/// @brief Проверяет допустимость XML 1.0 до записи, включая целостность суррогатных пар.
bool validXmlText(const QString& text)
{
    bool needLow = false;
    for (const QChar ch : text)
    {
        if (needLow)
        {
            if (!ch.isLowSurrogate())
                return false;
            needLow = false;
            continue;
        }

        const auto u = ch.unicode();
        if (ch.isLowSurrogate() || u == 0xfffe || u == 0xffff ||
            (u < 0x20 && u != 9 && u != 10 && u != 13))
            return false;

        needLow = ch.isHighSurrogate();
    }
    return !needLow;
}
} // namespace

//------------------------------------------------------------------------------

ContactsXmlExporter::ContactsXmlExporter(const ContactsProxyModel& model, QObject* parent)
    : QObject(parent), m_model(model)
{
    connect(&m_watcher, &QFutureWatcher<QString>::finished, this, [this] {
        const QString error = m_watcher.result();
        setBusy(false);
        if (error.isEmpty())
            emit saved(QDir::toNativeSeparators(m_path), m_count);
        else
            emit failed(error);
    });
}

//------------------------------------------------------------------------------

ContactsXmlExporter::~ContactsXmlExporter()
{
    m_watcher.waitForFinished();
}

//------------------------------------------------------------------------------

void ContactsXmlExporter::setBusy(bool value)
{
    if (m_busy == value)
        return;
    m_busy = value;
    emit busyChanged();
}

//------------------------------------------------------------------------------

ContactsXmlExporter::Rows ContactsXmlExporter::snapshot() const
{
    // Берём «№» из модели. После поиска исходные номера могут идти с пропусками.
    Rows rows;
    const int count = m_model.rowCount();
    rows.reserve(count);
    for (int i = 0; i < count; ++i)
    {
        const auto value = [this, i](int column) {
            return m_model.index(i, column).data(Qt::DisplayRole);
        };
        rows.append(
            Row{value(0).toInt(), value(1).toString(), value(2).toString(), value(3).toString()});
    }
    return rows;
}

//------------------------------------------------------------------------------

void ContactsXmlExporter::chooseFile(QWindow* owner)
{
    if (m_busy)
        return;

    setBusy(true);
    Rows rows = snapshot();

    QFileDialog dialog;
    dialog.setWindowTitle(tr("Экспорт контактов в XML"));
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setFileMode(QFileDialog::AnyFile);
    dialog.setNameFilter(tr("Файлы XML (*.xml)"));
    dialog.setDefaultSuffix("xml");
    dialog.setOption(QFileDialog::DontConfirmOverwrite, false);
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    dialog.setDirectory(QDir(dir).exists() && !dir.isEmpty() ? dir : QDir::homePath());
    dialog.selectFile("contacts.xml");

    if (owner)
    {
        dialog.winId();
        if (dialog.windowHandle())
            dialog.windowHandle()->setTransientParent(owner);
    }

    // После закрытия диалога возвращаем клавиатурный фокус окну Qt Quick.
    const QPointer<QWindow> window(owner);
    const int result = dialog.exec();
    if (window && window->isVisible())
        window->requestActivate();

    if (result != QDialog::Accepted || dialog.selectedFiles().value(0).isEmpty())
    {
        setBusy(false);
        return;
    }

    // После подтверждения не изменяем путь, выбранный в диалоге.
    m_path = dialog.selectedFiles().first();
    m_count = static_cast<int>(rows.size());
    m_watcher.setFuture(QtConcurrent::run([path = m_path, rows = std::move(rows)] {
        return ContactsXmlExporter::writeFile(path, rows);
    }));
}

//------------------------------------------------------------------------------

QString ContactsXmlExporter::writeFile(const QString& path, const Rows& rows)
{
    const QFileInfo target(path);
    if (target.suffix().compare("xml", Qt::CaseInsensitive) != 0)
        return tr("Выберите имя файла с расширением .xml");
    if (target.isSymLink() || (target.exists() && !target.isFile()))
        return tr("Выберите обычный файл XML");

    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly))
        return tr("Не удалось открыть файл для записи. %1").arg(file.errorString());

    QXmlStreamWriter xml(&file);
    xml.setAutoFormatting(true);
    xml.writeStartDocument();
    xml.writeStartElement("contacts");
    xml.writeAttribute("count", QString::number(rows.size()));

    for (const auto& row : rows)
    {
        if (!validXmlText(row.name) || !validXmlText(row.country) || !validXmlText(row.phone))
        {
            file.cancelWriting();
            return tr("В строке №%1 есть недопустимые для XML символы. "
                      "Исправьте запись и повторите экспорт.")
                .arg(row.number);
        }
        xml.writeStartElement("contact");
        xml.writeAttribute("number", QString::number(row.number));
        xml.writeTextElement("country", row.country);
        xml.writeTextElement("name", row.name);
        xml.writeTextElement("phone", row.phone);
        xml.writeEndElement();
        if (xml.hasError())
            break;
    }

    xml.writeEndElement();
    xml.writeEndDocument();
    if (xml.hasError())
    {
        const QString error = file.errorString();
        file.cancelWriting();
        return tr("Ошибка записи XML. %1").arg(error);
    }
    if (!file.commit())
        return tr("Не удалось сохранить XML. %1").arg(file.errorString());
    return {};
}
