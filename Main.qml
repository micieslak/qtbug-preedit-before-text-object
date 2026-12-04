import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    width: 640
    height: 360
    visible: true
    title: "Preedit before a text object"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Each line is a block. The coloured box is an inline text object "
                  + "(U+FFFC with a custom objectType). The buttons send a "
                  + "QInputMethodEvent with the preedit \"hello\" at the given position."
        }

        TextEdit {
            id: edit

            objectName: "edit"
            Layout.fillWidth: true
            Layout.preferredHeight: 120
            font.pixelSize: 22
            textFormat: TextEdit.PlainText
            focus: true

            Rectangle {
                anchors.fill: parent
                anchors.margins: -4
                z: -1
                color: "white"
                border.color: "#ccc"
            }
        }

        Flow {
            Layout.fillWidth: true
            spacing: 8

            Repeater {
                model: repro.cases
                delegate: Button {
                    required property var modelData
                    text: modelData.name
                    focusPolicy: Qt.NoFocus
                    onClicked: {
                        repro.setPreedit(edit, "", -1)
                        repro.setPreedit(edit, "hello", modelData.position)
                    }
                }
            }

            Button {
                text: "Clear the preedit"
                focusPolicy: Qt.NoFocus
                onClicked: repro.setPreedit(edit, "", -1)
            }
        }

        Item { Layout.fillHeight: true }
    }
}
