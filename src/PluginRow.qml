import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// One shell plugin: name as normal text, id in monospace, then its kinds and
// source, with the enable switch on the right. The switch reflects the list
// the CLI returned; a click asks the backend to run the command and the row
// updates again when the refreshed list arrives.
Item {
    id: row
    property var plugin: ({})
    property bool pending: false
    property bool interactive: true

    implicitHeight: 58

    readonly property bool isEnabled: plugin && plugin.enabled === true
    readonly property string pluginId: plugin && plugin.id ? plugin.id : ""
    readonly property string pluginName: plugin && plugin.name ? plugin.name : ""
    readonly property string pluginSource: plugin && plugin.source ? plugin.source : ""
    readonly property var pluginKinds: plugin && plugin.kinds ? plugin.kinds : []
    readonly property string kindsText: Array.isArray(pluginKinds) ? pluginKinds.join(", ")
                                                                   : String(pluginKinds)

    Rectangle {
        anchors.fill: parent
        radius: Math.min(4, theme.radius)
        color: hover.hovered ? "#191921" : "transparent"
        Behavior on color {
            ColorAnimation { duration: 90 }
        }
    }
    HoverHandler { id: hover }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: "#1c1c23"
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 6
        spacing: 10

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Text {
                    Layout.fillWidth: true
                    text: row.pluginName
                    color: "#ececf2"
                    font.pixelSize: 13
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                Text {
                    text: row.isEnabled ? qsTr("Enabled") : qsTr("Disabled")
                    color: row.isEnabled ? theme.accent : "#6c6c79"
                    font.pixelSize: 8
                    font.letterSpacing: 1
                    font.capitalization: Font.AllUppercase
                    textFormat: Text.PlainText
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 5

                Text {
                    text: row.pluginId
                    color: "#9aa4b2"
                    font.family: "monospace"
                    font.pixelSize: 10
                    elide: Text.ElideRight
                    Layout.maximumWidth: row.width * 0.4
                    textFormat: Text.PlainText
                }
                Text {
                    text: "·"
                    color: "#45454f"
                    font.pixelSize: 10
                    textFormat: Text.PlainText
                }
                Text {
                    Layout.fillWidth: true
                    text: row.kindsText
                    color: "#7b7b87"
                    font.pixelSize: 9
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                Text {
                    text: "·"
                    color: "#45454f"
                    font.pixelSize: 10
                    textFormat: Text.PlainText
                }
                Text {
                    text: row.pluginSource === "first-party" ? qsTr("first-party")
                                                             : qsTr("third-party")
                    color: "#666674"
                    font.pixelSize: 9
                    textFormat: Text.PlainText
                }
            }
        }

        Switch {
            id: toggle
            checked: false
            // A plugin the shell marks canDisable=false must stay on; its
            // switch is shown but cannot turn it off.
            enabled: row.interactive && !row.pending
                     && !(row.isEnabled && row.plugin.canDisable === false)
            Material.accent: theme.accent
            Material.roundedScale: theme.radius
            onClicked: backend.setPluginEnabled(row.pluginId, checked)
            ToolTip.visible: hover.hovered && !toggle.enabled && row.plugin.canDisable === false
            ToolTip.delay: 700
            ToolTip.text: qsTr("This plugin is required by the shell.")
        }

        // A click changes checked itself; re-apply the state the backend
        // actually reported once its command is no longer in flight.
        Binding {
            target: toggle
            property: "checked"
            value: row.isEnabled
            when: !row.pending && !backend.pluginBusy
            restoreMode: Binding.RestoreBindingOrValue
        }
    }
}
