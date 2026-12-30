import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Dialog {
    id: dialog
    objectName: "contactDialog"
    property string editingName: ""
    property string errorMessage: ""
    property bool stale: false
    readonly property bool editMode: editingName.length > 0
    property alias nameInput: nameField
    property alias phoneInput: phoneField
    property alias countryInput: countryComboBox
    signal saved()

    title: editMode ? qsTr("Редактирование контакта") : qsTr("Добавление контакта")
    modal: true
    anchors.centerIn: parent
    width: Math.min(420, parent.width - 32)
    onOpened: nameField.forceActiveFocus()

    ColumnLayout {
        width: parent.width
        spacing: 8
        Label { text: qsTr("Наименование") }
        TextField {
            id: nameField
            objectName: "dialogName"
            Layout.fillWidth: true
            placeholderText: qsTr("Введите имя")
            // Вставка длинного текста не должна молча обрезать имя.
            onAccepted: dialog.save()
        }

        Label { text: qsTr("Страна") }
        ComboBox {
            id: countryComboBox
            objectName: "dialogCountry"
            Layout.fillWidth: true
            model: contactsController.countries
            textRole: "name"
            valueRole: "code"
            onActivated: phoneField.changeCountry(model[currentIndex])
        }

        Label {
            text: qsTr("Телефон") + "  (" +
                  contactsController.countries[countryComboBox.currentIndex >= 0
                                               ? countryComboBox.currentIndex : 0].prefixes.join(" / ") + ")"
        }
        PhoneField {
            id: phoneField
            objectName: "dialogPhone"
            Layout.fillWidth: true
            onAccepted: dialog.save()
        }
        Label {
            Layout.fillWidth: true
            text: dialog.stale ? dialog.errorMessage
                  : (nameField.text !== dialog.editingName &&
                     nameField.text.trim().length > contactsController.maxNameLength)
                    ? qsTr("Сократите имя до %1 символов").arg(contactsController.maxNameLength)
                    : dialog.errorMessage
            visible: text.length > 0
            color: "#b42318"
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }
    }

    footer: DialogButtonBox {
        Button {
            text: dialog.editMode ? qsTr("Сохранить") : qsTr("Добавить")
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            enabled: !dialog.stale
            onClicked: dialog.save()
        }
        Button {
            text: qsTr("Отмена")
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }

    function markStale() {
        if (visible && editMode) {
            stale = true
            errorMessage = qsTr("Контакт изменён или удалён в другом окне. Откройте его заново.")
        }
    }

    function openForAdd() {
        showContact("", "", 0)
    }

    function openForEdit(row) {
        const contact = contactsController.getContact(row)
        if (contact.name !== undefined)
            showContact(contact.name, contact.phone, countryComboBox.indexOfValue(contact.country))
    }

    function openForRepair() {
        const row = contactsController.repairRow()
        if (row < 0)
            return
        openForEdit(row)
        const rule = countryComboBox.model[countryComboBox.currentIndex]
        const previous = phoneField.text
        if (rule.prefixes.indexOf(previous.split("-")[0]) < 0) {
            phoneField.changeCountry(rule)
            errorMessage = qsTr("Прежний номер %1. Проверьте новый префикс перед сохранением.").arg(previous)
        }
    }

    function showContact(name, phone, index) {
        editingName = name
        errorMessage = ""
        stale = false
        nameField.text = name
        countryComboBox.currentIndex = index
        phoneField.loadNumber(phone, countryComboBox.model[index])
        open()
    }

    function save() {
        if (stale || !visible)
            return
        errorMessage = contactsController.updateContact(editingName, nameField.text,
                                                       phoneField.text, countryComboBox.currentValue)
        if (!errorMessage.length) {
            accept()
            saved()
        }
    }
}