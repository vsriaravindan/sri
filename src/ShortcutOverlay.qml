import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The `?` overlay: every shortcut in one place. Clicking the dimmed area or
// pressing ?, Q, Esc closes it through the window's shortcuts.
Item {
    id: overlay
    property bool shown: false
    signal dismissed()

    visible: shown
    z: 50

    Rectangle {
        anchors.fill: parent
        color: "#050508"
        opacity: 0.8

        MouseArea {
            anchors.fill: parent
            onClicked: overlay.dismissed()
        }
    }

    Rectangle {
        width: Math.min(440, overlay.width - 64)
        implicitHeight: content.implicitHeight + 40
        anchors.centerIn: parent
        color: "#141419"
        border.color: "#2c2c36"
        border.width: 1
        radius: Math.min(4, theme.radius)

        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: 20
            spacing: 14

            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Keyboard shortcuts")
                    color: "#ececf2"
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    textFormat: Text.PlainText
                }
                Text {
                    text: "?"
                    color: theme.accent
                    font.pixelSize: 16
                    textFormat: Text.PlainText
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: "#26262f"
            }

            Repeater {
                model: [
                    { keys: "Q", text: qsTr("Quit sri") },
                    { keys: "R", text: qsTr("Refresh status and plugins") },
                    { keys: "Space", text: qsTr("Refresh, same as R") },
                    { keys: "?", text: qsTr("Show or hide this overlay") },
                    { keys: "Esc", text: qsTr("Close this overlay") }
                ]

                delegate: RowLayout {
                    Layout.fillWidth: true
                    spacing: 14

                    Rectangle {
                        implicitWidth: Math.max(28, keyText.implicitWidth + 14)
                        implicitHeight: 24
                        color: "#1c1c24"
                        border.color: "#31313c"
                        border.width: 1
                        radius: Math.min(4, theme.radius)

                        Text {
                            id: keyText
                            anchors.centerIn: parent
                            text: modelData.keys
                            color: theme.accent
                            font.family: "monospace"
                            font.pixelSize: 11
                            textFormat: Text.PlainText
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        text: modelData.text
                        color: "#b9b9c4"
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                    }
                }
            }
        }
    }
}
