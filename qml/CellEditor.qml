import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// Один редактор на всю таблицу. Делегаты TableView могут переиспользоваться.
Popup {
    id: editor
    objectName: "cellEditor"
    property int fieldColumn: 0
    property string editingName: ""
    property string message: ""
    property bool stale: false
    property real cellX: 0
    property real cellY: 0
    property real cellWidth: 0
    signal saved()

    modal: true
    dim: false
    focus: true
    padding: 4
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    width: Math.max(cellWidth + 8, 240)
    x: Math.max(0, Math.min(cellX - padding, parent.width - width))
    y: Math.max(0, Math.min(cellY - padding, parent.height - height))
    onOpened: {
        if (fieldColumn === 1) {
            country.forceActiveFocus()
            country.popup.open()
        } else {
            const field = fieldColumn === 2 ? nameField : phoneField
            field.forceActiveFocus()
            field.selectAll()
        }
    }

    background: Rectangle {
        color: editor.palette.window
        border.color: "#2574ad"
        radius: 4
    }

    contentItem: ColumnLayout {
        spacing: 4
        ComboBox {
            id: country
            objectName: "cellCountry"
            visible: editor.fieldColumn === 1
            Layout.fillWidth: true
            model: contactsController.countries
            textRole: "name"
            valueRole: "code"
            onActivated: phoneField.changeCountry(model[currentIndex])
            Keys.enabled: !popup.visible
            Keys.onReturnPressed: editor.save()
        }
        TextField {
            id: nameField
            objectName: "cellName"
            visible: editor.fieldColumn === 2
            Layout.fillWidth: true
            onAccepted: editor.save()
        }
        PhoneField {
            id: phoneField
            objectName: "cellPhone"
            visible: editor.fieldColumn === 3
            Layout.fillWidth: true
            onAccepted: editor.save()
        }
        Label {
            visible: editor.fieldColumn === 1
            text: qsTr("Номер") + "  " + phoneField.text
            textFormat: Text.PlainText
        }
        Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: editor.message
            color: "#b42318"
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            Button {
                text: qsTr("Сохранить")
                enabled: !editor.stale
                Layout.fillWidth: true
                onClicked: editor.save()
            }
            Button {
                text: qsTr("Отмена")
                onClicked: editor.close()
            }
        }
    }

    function begin(cell, sourceRow, col) {
        const item = contactsController.getContact(sourceRow)
        if (item.name === undefined || col < 1 || col > 3)
            return
        const point = cell.mapToItem(parent, 0, 0)
        cellX = point.x
        cellY = point.y
        cellWidth = cell.width
        fieldColumn = col
        stale = false
        message = ""
        editingName = item.name
        nameField.text = item.name
        country.currentIndex = country.indexOfValue(item.country)
        phoneField.loadNumber(item.phone, country.model[country.currentIndex])
        open()
    }

    function markStale() {
        if (visible) {
            stale = true
            message = qsTr("Запись изменилась. Откройте ячейку заново.")
        }
    }

    function save() {
        if (stale || !visible)
            return
        message = contactsController.updateContact(editingName, nameField.text,
                                                  phoneField.text, country.currentValue)
        if (!message.length) {
            close()
            saved()
        }
    }
}