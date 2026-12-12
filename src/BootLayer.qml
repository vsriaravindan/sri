import QtQuick
import QtQuick.Layouts

// One privileged boot layer. The neon-mode script reports a single aggregate
// boot state, so each layer is labelled from that state rather than claiming
// a precision the CLI does not expose.
ColumnLayout {
    id: layer
    property string label: ""
    property string state: "none"
    property color textColor: "#d5d5dd"
    property color dimColor: "#85858f"

    spacing: 3

    function applied() {
        return state === "done"
    }

    function pending() {
        return state === "partial" || state === "pending" || state === "pending-revert"
    }

    function statusText() {
        switch (state) {
        case "done":
            return qsTr("Applied")
        case "partial":
            return qsTr("Password pending")
        case "pending-revert":
            return qsTr("Revert pending")
        case "none":
            return qsTr("Stock")
        case "pending":
            return qsTr("Pending")
        default:
            return state.length > 0 ? state : qsTr("Unknown")
        }
    }

    function statusColor() {
        return applied() ? theme.accent : pending() ? "#ffd166" : dimColor
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 7

        Rectangle {
            width: 6
            height: 6
            radius: 3
            color: layer.statusColor()
            Layout.alignment: Qt.AlignVCenter
        }
        Text {
            Layout.fillWidth: true
            text: layer.label
            color: layer.textColor
            font.pixelSize: 11
            elide: Text.ElideRight
            textFormat: Text.PlainText
        }
    }

    Text {
        Layout.leftMargin: 13
        Layout.fillWidth: true
        text: layer.statusText()
        color: layer.statusColor()
        font.pixelSize: 10
        elide: Text.ElideRight
        textFormat: Text.PlainText
    }
}
