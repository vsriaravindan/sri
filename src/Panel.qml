import QtQuick
import QtQuick.Layouts

// A bordered section with a small uppercase heading and an optional hint.
// Content goes in the default property, so a Panel reads like a ColumnLayout.
Rectangle {
    id: panel
    property string title: ""
    property string hint: ""
    property color panelColor: "#121216"
    property color borderColor: "#24242c"
    property color titleColor: "#8d8d9a"
    property color hintColor: "#63636f"

    default property alias content: contentColumn.data

    implicitWidth: 320
    implicitHeight: layout.implicitHeight + 36
    color: panelColor
    border.color: borderColor
    border.width: 1
    radius: Math.min(4, theme.radius)

    ColumnLayout {
        id: layout
        anchors.fill: parent
        anchors.margins: 18
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                Layout.fillWidth: true
                text: panel.title
                color: panel.titleColor
                font.pixelSize: 10
                font.letterSpacing: 2
                font.weight: Font.DemiBold
                font.capitalization: Font.AllUppercase
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
            Text {
                visible: panel.hint.length > 0
                text: panel.hint
                color: panel.hintColor
                font.pixelSize: 10
                elide: Text.ElideRight
                Layout.maximumWidth: panel.width * 0.55
                textFormat: Text.PlainText
            }
        }

        ColumnLayout {
            id: contentColumn
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12
        }
    }
}
