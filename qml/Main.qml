import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

ApplicationWindow {
    id: root

    footer: Rectangle {
        implicitHeight: 36

        color: "#f3f5f7"

        RowLayout {
            anchors.fill: parent

            anchors.leftMargin: 16
            anchors.rightMargin: 16

            spacing: 8

            Rectangle {
                implicitWidth: 10
                implicitHeight: 10

                radius: 5

                color: startupError.length > 0
                       ? "#b42318"
                       : connectionStatus.online
                         ? "#16803c"
                         : connectionStatus.error.length > 0
                           ? "#b42318"
                           : "#b26a00"
            }

            Label {
                Layout.fillWidth: true

                color: "#243244"

                textFormat: Text.PlainText

                elide: Text.ElideRight

                text: startupError.length > 0
                      ? qsTr("Сеть отключена из-за ошибки БД")
                      : "TCP · " + connectionStatus.text
                        + (connectionStatus.error.length > 0
                           ? " — " + connectionStatus.error
                           : "")
            }
        }
    }

    width: 1000
    height: 600
    minimumWidth: 640
    minimumHeight: 400

    visible: true
    title: qsTr("Phone Contacts")

    Component.onCompleted: {
        if (startupError.length > 0)
            storageErrorDialog.showError(startupError)
    }

    Connections {
        target: contactsController

        function onSyncError(message) {
            storageErrorDialog.showError(
                message,
                qsTr("Ошибка синхронизации")
            )
        }

        function onRemoteApplied(key) {
            tableView.selectedRow = -1
            if (contactDialog.editingName === key)
                contactDialog.markStale()
        }

        function onSnapshotApplied(changedNames) {
            tableView.selectedRow = -1
            if (changedNames.indexOf(contactDialog.editingName) >= 0)
                contactDialog.markStale()
        }
    }

    Dialog {
        id: storageErrorDialog

        title: qsTr("Ошибка базы данных")
        modal: true

        anchors.centerIn: parent

        width: Math.min(root.width - 48, 500)

        standardButtons: Dialog.Ok

        onClosed: {
            if (startupError.length > 0)
                root.close()
        }

        Label {
            id: storageErrorLabel

            width: parent.width

            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }

        function showError(message, heading) {
            title = heading || qsTr("Ошибка базы данных")

            storageErrorLabel.text = message

            open()
        }
    }

    Dialog {
        id: contactDialog

        property string errorMessage: ""

        property string editingName: ""

        property bool stale: false

        readonly property bool editMode: editingName.length > 0

        title: editMode
               ? qsTr("Редактирование контакта")
               : qsTr("Добавление контакта")

        modal: true

        anchors.centerIn: parent
        width: 400

        footer: DialogButtonBox {
            Button {
                enabled: !contactDialog.stale

                text: contactDialog.editMode
                      ? qsTr("Сохранить")
                      : qsTr("Добавить")

                DialogButtonBox.buttonRole: DialogButtonBox.ActionRole

                onClicked: {
                    if (contactDialog.editMode) {
                        contactDialog.errorMessage =
                                contactsController.updateContact(
                                    contactDialog.editingName,
                                    nameField.text,
                                    phoneField.text,
                                    countryComboBox.currentValue
                                    )
                    } else {
                        contactDialog.errorMessage =
                                contactsController.addContact(
                                    nameField.text,
                                    phoneField.text,
                                    countryComboBox.currentValue
                                    )
                    }

                    if (contactDialog.errorMessage.length === 0) {
                        tableView.selectedRow = -1
                        contactDialog.accept()
                    }
                }
            }

            Button {
                text: qsTr("Отмена")

                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
        }

        ColumnLayout {
            width: parent.width
            spacing: 10

            Label {
                text: qsTr("Наименование")
            }

            TextField {
                id: nameField
                Layout.fillWidth: true
                placeholderText: qsTr("Введите имя")
            }

            Label {
                text: qsTr("Страна")
            }

            ComboBox {
                id: countryComboBox
                Layout.fillWidth: true

                textRole: "name"
                valueRole: "code"

                model: [
                    { name: "Россия", code: 8 },
                    { name: "США", code: 1 },
                    { name: "Украина", code: 38 }
                ]
            }

            Label {
                text: qsTr("Телефон")
            }

            TextField {
                id: phoneField
                Layout.fillWidth: true

                inputMask: countryComboBox.currentValue === 38
                           ? "+00-000-000-00-00;_"
                           : "+0-000-000-00-00;_"

                inputMethodHints: Qt.ImhDialableCharactersOnly
            }

            Label {
                Layout.fillWidth: true

                text: contactDialog.errorMessage
                textFormat: Text.PlainText

                color: "#c62828"

                visible: text.length > 0
                wrapMode: Text.WordWrap
            }
        }

        onOpened: {
            nameField.forceActiveFocus()
        }

        function markStale() {
            if (visible && editMode) {
                stale = true
                errorMessage = qsTr("Контакт изменён или удалён в другом окне. Откройте его заново.")
            }
        }

        function openForAdd() {
            editingName = ""
            stale = false
            errorMessage = ""

            nameField.clear()

            countryComboBox.currentIndex = 0

            phoneField.clear()

            open()
        }

        function openForEdit(row) {
            let contact = contactsController.getContact(row)

            if (contact.name === undefined)
                return

            editingName = contact.name

            stale = false
            errorMessage = ""

            nameField.text = contact.name

            countryComboBox.currentIndex =
                countryComboBox.indexOfValue(contact.country)

            phoneField.text = contact.phone

            open()
        }
    }

    Menu {
        id: contextMenu

        MenuItem {
            text: qsTr("Добавить")
            onTriggered: contactDialog.openForAdd()
        }

        MenuSeparator {}

        MenuItem {
            text: qsTr("Редактировать")
            enabled: tableView.selectedRow >= 0

            onTriggered: root.editSelectedContact()
        }

        MenuItem {
            text: qsTr("Удалить")
            enabled: tableView.selectedRow >= 0

            onTriggered: root.removeSelectedContact()
        }
    }

    RowLayout {
        id: toolbar

        enabled: startupError.length === 0

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 16

        spacing: 8

        Button {
            text: qsTr("Добавить")

            onClicked: contactDialog.openForAdd()
        }

        Button {
            text: qsTr("Редактировать")
            enabled: tableView.selectedRow >= 0

            onClicked: root.editSelectedContact()
        }

        Button {
            text: qsTr("Удалить")
            enabled: tableView.selectedRow >= 0

            onClicked: root.removeSelectedContact()
        }

        TextField {
            id: searchField

            Layout.fillWidth: true

            placeholderText: qsTr("Поиск контактов...")

            onTextChanged: {
                tableView.selectedRow = -1

                contactsProxyModel.setFilterFixedString(text)
            }
        }
    }

    HorizontalHeaderView {
        id: horizontalHeader

        anchors.top: toolbar.bottom
        anchors.left: tableView.left
        anchors.right: tableView.right
        anchors.topMargin: 12

        syncView: tableView
        clip: true
    }

    TableView {
        id: tableView

        enabled: startupError.length === 0

        property int selectedRow: -1

        anchors.top: horizontalHeader.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        anchors.leftMargin: 16
        anchors.rightMargin: 16
        anchors.bottomMargin: 16

        model: contactsProxyModel

        columnSpacing: 1
        rowSpacing: 1
        clip: true

        columnWidthProvider: function(column) {
            switch (column) {
            case 0: return 60
            case 1: return 150
            case 2: return 250
            case 3: return 220
            default: return 100
            }
        }

        delegate: Rectangle {
            implicitHeight: 40

            color: tableView.selectedRow === row
                   ? "#cce4ff"
                   : (row % 2 === 0 ? "#ffffff" : "#f0f0f0")

            border.color: "#cccccc"

            Text {
                anchors.centerIn: parent
                text: display
                color: "#222222"
            }

            MouseArea {
                anchors.fill: parent

                acceptedButtons: Qt.LeftButton | Qt.RightButton

                onClicked: function(mouse) {
                    tableView.selectedRow = row

                    if (mouse.button === Qt.RightButton)
                        contextMenu.popup()
                }

                onDoubleClicked: function(mouse) {
                    if (mouse.button === Qt.LeftButton) {
                        tableView.selectedRow = row
                        root.editSelectedContact()
                    }
                }
            }
        }

        ScrollBar.vertical: ScrollBar {}
        ScrollBar.horizontal: ScrollBar {}
    }

    function editSelectedContact() {
        let row = contactsProxyModel.sourceRow(
                tableView.selectedRow
                )

        if (row >= 0)
            contactDialog.openForEdit(row)
    }

    function removeSelectedContact() {
        let row = contactsProxyModel.sourceRow(
                tableView.selectedRow
                )

        if (row < 0)
            return

        const error = contactsController.removeContact(row)

        if (error.length > 0)
            storageErrorDialog.showError(error)
        else
            tableView.selectedRow = -1
    }
}