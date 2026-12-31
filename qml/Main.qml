import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

ApplicationWindow {
    id: root

    readonly property bool repairing: contactsController.repairMessage.length > 0

    footer: Rectangle {
        implicitHeight: 42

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

                color: startupError.length > 0 || root.repairing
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
                      : root.repairing ? contactsController.repairMessage
                      : "TCP · " + connectionStatus.text
                        + (connectionStatus.error.length > 0
                           ? " — " + connectionStatus.error
                           : "")
            }
            Button {
                visible: root.repairing
                text: qsTr("Исправить")
                onClicked: contactDialog.openForRepair()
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
            if (cellEditor.editingName === key)
                cellEditor.markStale()
            if (contactDialog.editingName === key)
                contactDialog.markStale()
        }

        function onSnapshotApplied(changedNames) {
            tableView.selectedRow = -1
            if (changedNames.indexOf(cellEditor.editingName) >= 0)
                cellEditor.markStale()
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

    Connections {
        target: xmlExporter
        function onSaved(path, count) {
            exportResult.showResult(qsTr("Экспорт завершён"),
                                    qsTr("Записано строк — %1").arg(count) + "\n" + path)
        }
        function onFailed(message) {
            exportResult.showResult(qsTr("Ошибка экспорта"), message)
        }
    }

    Dialog {
        id: exportResult
        objectName: "exportResult"
        modal: true
        anchors.centerIn: parent
        width: Math.min(root.width - 48, 480)
        standardButtons: Dialog.Ok

        Label {
            id: resultText
            width: parent.width
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }

        function showResult(heading, message) {
            title = heading
            resultText.text = message
            open()
        }
    }

    ContactDialog {
        id: contactDialog
        onSaved: tableView.selectedRow = -1
    }

    CellEditor {
        id: cellEditor
        parent: root.contentItem
        onSaved: tableView.selectedRow = -1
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
            objectName: "searchField"

            Layout.fillWidth: true

            placeholderText: qsTr("Поиск контактов...")

            onTextChanged: {
                tableView.selectedRow = -1

                contactsProxyModel.setFilterFixedString(text)
            }
        }

        Button {
            objectName: "exportButton"
            enabled: !xmlExporter.busy
            text: xmlExporter.busy ? qsTr("Запись…") : qsTr("Экспорт XML")
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Сохранить все строки с учётом поиска")
            onClicked: xmlExporter.chooseFile(root)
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
        objectName: "contactsTable"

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
            id: cell
            objectName: "cell_" + row + "_" + column
            implicitHeight: 40
            clip: true

            color: tableView.selectedRow === row
                   ? "#cce4ff"
                   : (row % 2 === 0 ? "#ffffff" : "#f0f0f0")

            border.color: "#cccccc"

            Text {
                anchors.fill: parent
                anchors.margins: 6
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                text: typeof display === "undefined" || display === null ? "" : String(display)
                textFormat: Text.PlainText
                elide: Text.ElideRight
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
                        if (column > 0)
                            cellEditor.begin(cell, contactsProxyModel.sourceRow(row), column)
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