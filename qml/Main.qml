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

    TableView {
        anchors.fill: parent
        anchors.margins: 16

        model: contactsModel

        columnSpacing: 1
        rowSpacing: 1
        clip: true

        delegate: Rectangle {
            implicitWidth: 200
            implicitHeight: 40

            color: row % 2 === 0 ? "#ffffff" : "#f0f0f0"
            border.color: "#cccccc"

            Text {
                anchors.centerIn: parent
                text: display
                color: "#222222"
            }
        }
    }
}