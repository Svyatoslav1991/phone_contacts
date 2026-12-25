import QtQuick 2.15
import QtQuick.Controls 2.15

ApplicationWindow {
    id: root

    width: 1000
    height: 600
    minimumWidth: 640
    minimumHeight: 400

    visible: true
    title: qsTr("Phone Contacts")

    HorizontalHeaderView {
        id: horizontalHeader

        anchors.top: parent.top
        anchors.left: tableView.left
        anchors.right: tableView.right
        anchors.topMargin: 16

        syncView: tableView
        clip: true
    }

    TableView {
        id: tableView

        property int selectedRow: -1

        anchors.top: horizontalHeader.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        anchors.leftMargin: 16
        anchors.rightMargin: 16
        anchors.bottomMargin: 16

        model: contactsModel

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

                onClicked: {
                    tableView.selectedRow = row
                }
            }
        }

        ScrollBar.vertical: ScrollBar {}
        ScrollBar.horizontal: ScrollBar {}
    }
}