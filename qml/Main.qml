
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

ApplicationWindow {
    id: root

    width: 1000
    height: 600

    minimumWidth: 640
    minimumHeight: 400

    visible: true
    title: qsTr("Phone Contacts")

    ColumnLayout {
        anchors.centerIn: parent
        spacing: 16

        Label {
            text: qsTr("Phone Contacts")
            font.pixelSize: 32
            font.bold: true

            Layout.alignment: Qt.AlignHCenter
        }

        Label {
            text: qsTr("Application initialized")
            font.pixelSize: 16

            Layout.alignment: Qt.AlignHCenter
        }

        Label {
            text: qsTr("Version 0.1.0")

            Layout.alignment: Qt.AlignHCenter
        }
    }
}
