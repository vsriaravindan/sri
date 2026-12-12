import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1080
    height: 800
    minimumWidth: 960
    minimumHeight: 640
    visible: true
    title: qsTr("sri")
    color: "#0b0b0e"

    Material.theme: Material.Dark
    Material.accent: win.accent
    Material.primary: win.accent
    Material.roundedScale: theme.radius

    readonly property color accent: theme.accent
    readonly property color accentInk: theme.accentForeground === "black" ? "#0b0b0e" : "#ffffff"
    readonly property color textColor: "#ececf2"
    readonly property color dim: "#a0a0ac"
    readonly property color faint: "#6c6c79"
    readonly property color danger: "#ff5d6c"
    readonly property bool keyboardFree: !filterField.activeFocus && !helpVisible && !backend.busy

    property bool helpVisible: false

    // Filtering happens in QML against the plain list the backend parsed, so
    // it updates as the user types and never goes through a command.
    property var shownPlugins: {
        const query = filterField.text.trim().toLowerCase()
        const all = backend.plugins
        if (query.length === 0)
            return all
        const matches = []
        for (let index = 0; index < all.length; ++index) {
            const plugin = all[index]
            const kinds = Array.isArray(plugin.kinds) ? plugin.kinds.join(" ") : ""
            const haystack = (plugin.id + " " + plugin.name + " " + kinds + " " + plugin.source).toLowerCase()
            if (haystack.indexOf(query) !== -1)
                matches.push(plugin)
        }
        return matches
    }

    function modeChipText() {
        if (!backend.pluginInstalled)
            return qsTr("NO PLUGIN")
        if (!backend.statusLoaded)
            return qsTr("READING")
        return backend.enabled ? qsTr("NEON ON") : qsTr("NEON OFF")
    }

    function modeChipColor() {
        if (!backend.pluginInstalled)
            return win.danger
        if (!backend.statusLoaded)
            return win.faint
        return backend.enabled ? win.accent : win.faint
    }

    function modeCaption() {
        if (!backend.pluginInstalled)
            return qsTr("The neon-mode plugin is not installed.")
        if (!backend.statusLoaded)
            return backend.statusError.length > 0 ? qsTr("Status unavailable.") : qsTr("Reading status…")
        if (!backend.enabled) {
            if (backend.boot === "done")
                return qsTr("Desktop off; login and boot are still neon.")
            if (backend.boot === "partial")
                return qsTr("Desktop off; login and boot were left partly applied.")
            if (backend.boot === "pending-revert")
                return qsTr("Desktop off; the boot revert is still pending.")
            return qsTr("Off — desktop and boot are stock.")
        }
        if (backend.boot === "done")
            return qsTr("On — desktop, login and boot.")
        if (backend.boot === "partial")
            return qsTr("On — desktop only; login and boot still pending.")
        if (backend.boot === "pending-revert")
            return qsTr("Desktop on; the previous boot theme is still pending revert.")
        if (backend.boot === "none")
            return qsTr("On — desktop only; boot theming not published.")
        return qsTr("On — boot state: %1.").arg(backend.boot)
    }

    function bootLabel(state) {
        switch (state) {
        case "done":
            return qsTr("Done")
        case "partial":
            return qsTr("Partial")
        case "pending-revert":
            return qsTr("Pending revert")
        case "pending":
            return qsTr("Pending")
        case "none":
            return qsTr("None")
        default:
            return state.length > 0 ? state : qsTr("Unknown")
        }
    }

    function bootColor(state) {
        if (!backend.statusLoaded)
            return win.faint
        switch (state) {
        case "done":
            return win.accent
        case "partial":
        case "pending":
        case "pending-revert":
            return "#ffd166"
        default:
            return win.faint
        }
    }

    function bootNote(state) {
        switch (state) {
        case "done":
            return qsTr("The privileged layers are applied.")
        case "partial":
            return qsTr("Desktop is neon; login and boot need the password.")
        case "pending-revert":
            return qsTr("Desktop is reverted; run neon-mode off to retry the boot revert.")
        case "none":
            return qsTr("No privileged layer has been written.")
        default:
            return qsTr("Republish runs neon-mode on again to finish these.")
        }
    }

    function busyText() {
        switch (backend.busyAction) {
        case "on":
            return qsTr("Applying neon mode — the password dialog can stay open; this can take a minute.")
        case "off":
            return qsTr("Reverting neon mode — the password dialog can stay open; this can take a minute.")
        case "desktop-on":
            return qsTr("Applying the desktop half…")
        case "desktop-off":
            return qsTr("Reverting the desktop half…")
        case "republish":
            return qsTr("Republishing login and boot themes — the password dialog can stay open.")
        default:
            return qsTr("Working…")
        }
    }

    function pluginHint() {
        if (!backend.pluginsLoaded)
            return qsTr("Reading…")
        return qsTr("%n plugins", "", win.shownPlugins.length)
    }

    function statusValue(value) {
        return backend.statusLoaded && value.length > 0 ? value : "—"
    }

    Shortcut {
        sequence: "Q"
        context: Qt.ApplicationShortcut
        enabled: !filterField.activeFocus
        onActivated: Qt.quit()
    }
    Shortcut {
        sequence: "R"
        context: Qt.ApplicationShortcut
        enabled: win.keyboardFree
        onActivated: backend.refresh()
    }
    Shortcut {
        sequence: "Space"
        context: Qt.ApplicationShortcut
        enabled: win.keyboardFree
        onActivated: backend.refresh()
    }
    Shortcut {
        sequence: "?"
        context: Qt.ApplicationShortcut
        enabled: !filterField.activeFocus
        onActivated: {
            filterField.focus = false
            win.helpVisible = !win.helpVisible
        }
    }
    Shortcut {
        sequence: "Escape"
        context: Qt.ApplicationShortcut
        enabled: win.helpVisible
        onActivated: win.helpVisible = false
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 24
            spacing: 14

            // ------------------------------------------------------------ header
            RowLayout {
                Layout.fillWidth: true
                spacing: 16

                RowLayout {
                    spacing: 12

                    Rectangle {
                        width: 4
                        height: 36
                        color: win.accent
                        Layout.alignment: Qt.AlignVCenter
                    }
                    ColumnLayout {
                        spacing: 0

                        Text {
                            text: "sri"
                            color: win.textColor
                            font.pixelSize: 26
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1
                            textFormat: Text.PlainText
                        }
                        Text {
                            text: qsTr("Neon stack control")
                            color: win.faint
                            font.pixelSize: 9
                            font.letterSpacing: 2
                            font.capitalization: Font.AllUppercase
                            textFormat: Text.PlainText
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                Rectangle {
                    implicitWidth: chipRow.implicitWidth + 20
                    implicitHeight: 26
                    color: backend.enabled && backend.statusLoaded ? Qt.rgba(win.accent.r, win.accent.g,
                                                                             win.accent.b, 0.12)
                                                                   : "transparent"
                    border.color: win.modeChipColor()
                    border.width: 1
                    radius: Math.min(4, theme.radius)

                    RowLayout {
                        id: chipRow
                        anchors.centerIn: parent
                        spacing: 7

                        Rectangle {
                            width: 6
                            height: 6
                            radius: 3
                            color: win.modeChipColor()
                        }
                        Text {
                            text: win.modeChipText()
                            color: win.modeChipColor()
                            font.pixelSize: 9
                            font.letterSpacing: 1.4
                            font.weight: Font.DemiBold
                            textFormat: Text.PlainText
                        }
                    }
                }

                Button {
                    id: refreshButton
                    text: qsTr("Refresh")
                    flat: true
                    enabled: !backend.busy
                    padding: 8
                    Material.roundedScale: theme.radius
                    Material.accent: win.accent
                    Material.foreground: win.textColor
                    onClicked: backend.refresh()

                    contentItem: RowLayout {
                        spacing: 7

                        Rectangle {
                            implicitWidth: 18
                            implicitHeight: 18
                            color: "#1a1a21"
                            border.color: "#30303a"
                            border.width: 1
                            radius: Math.min(3, theme.radius)

                            Text {
                                anchors.centerIn: parent
                                text: "R"
                                color: win.accent
                                font.family: "monospace"
                                font.pixelSize: 10
                                textFormat: Text.PlainText
                            }
                        }
                        Text {
                            text: refreshButton.text
                            color: win.textColor
                            font.pixelSize: 11
                            textFormat: Text.PlainText
                        }
                    }
                }

                Button {
                    id: helpButton
                    text: "?"
                    flat: true
                    implicitWidth: 34
                    implicitHeight: 32
                    font.pixelSize: 15
                    Material.roundedScale: theme.radius
                    Material.accent: win.accent
                    Material.foreground: win.textColor
                    onClicked: win.helpVisible = !win.helpVisible
                }
            }

            // ------------------------------------------------------- error banner
            Rectangle {
                Layout.fillWidth: true
                visible: backend.errorMessage.length > 0
                Layout.preferredHeight: bannerRow.implicitHeight + 12
                color: "#1a0f12"
                border.color: "#59232b"
                border.width: 1
                radius: Math.min(4, theme.radius)

                RowLayout {
                    id: bannerRow
                    anchors.fill: parent
                    anchors.margins: 6
                    spacing: 10

                    Rectangle {
                        width: 3
                        implicitHeight: 20
                        color: win.danger
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1

                        Text {
                            text: qsTr("Command failed")
                            color: "#ffb3ba"
                            font.pixelSize: 9
                            font.weight: Font.DemiBold
                            font.capitalization: Font.AllUppercase
                            font.letterSpacing: 1
                            textFormat: Text.PlainText
                        }
                        Text {
                            Layout.fillWidth: true
                            text: backend.errorMessage
                            color: "#ffd9dd"
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            textFormat: Text.PlainText
                        }
                    }
                    Button {
                        text: qsTr("Dismiss")
                        flat: true
                        font.pixelSize: 9
                        padding: 4
                        implicitHeight: 24
                        Material.roundedScale: theme.radius
                        Material.accent: win.accent
                        onClicked: backend.dismissError()
                    }
                }
            }

            // ------------------------------------------------------------- body
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 16

                Flickable {
                    id: leftScroll
                    objectName: "leftScroll"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 582
                    Layout.minimumWidth: 440
                    Layout.maximumWidth: 640
                    clip: true
                    contentWidth: width
                    contentHeight: leftContent.implicitHeight
                    boundsBehavior: Flickable.StopAtBounds
                    flickableDirection: Flickable.VerticalFlick

                    ScrollBar.vertical: ScrollBar {
                        objectName: "leftBar"
                        policy: ScrollBar.AsNeeded
                        width: 6
                    }

                    ColumnLayout {
                        id: leftContent
                        width: leftScroll.width
                        spacing: 14

                        // ---------------------------------------------- neon mode
                        Panel {
                            Layout.fillWidth: true
                            title: qsTr("Neon mode")
                            hint: qsTr("desktop + login + boot")

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 14

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Text {
                                        text: qsTr("Neon mode")
                                        color: win.textColor
                                        font.pixelSize: 13
                                        textFormat: Text.PlainText
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: win.modeCaption()
                                        color: win.dim
                                        font.pixelSize: 10
                                        wrapMode: Text.WordWrap
                                        maximumLineCount: 2
                                        elide: Text.ElideRight
                                        textFormat: Text.PlainText
                                    }
                                }
                                Switch {
                                    id: masterSwitch
                                    checked: false
                                    enabled: backend.pluginInstalled && !backend.busy
                                    Material.accent: win.accent
                                    Material.roundedScale: theme.radius
                                    onClicked: backend.setNeonMode(checked)
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                height: 1
                                color: "#202027"
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 14

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Text {
                                        text: qsTr("Desktop only")
                                        color: win.textColor
                                        font.pixelSize: 13
                                        textFormat: Text.PlainText
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: qsTr("Theme, GTK and icons without a password.")
                                        color: win.dim
                                        font.pixelSize: 10
                                        wrapMode: Text.WordWrap
                                        maximumLineCount: 2
                                        elide: Text.ElideRight
                                        textFormat: Text.PlainText
                                    }
                                }
                                Switch {
                                    id: desktopSwitch
                                    checked: false
                                    enabled: backend.pluginInstalled && !backend.busy
                                    Material.accent: win.accent
                                    Material.roundedScale: theme.radius
                                    onClicked: backend.setDesktopOnly(checked)
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                visible: backend.busy
                                spacing: 10

                                BusyIndicator {
                                    running: backend.busy
                                    implicitWidth: 20
                                    implicitHeight: 20
                                    Material.accent: win.accent
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: win.busyText()
                                    color: "#ffd166"
                                    font.pixelSize: 10
                                    wrapMode: Text.WordWrap
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                visible: !backend.pluginInstalled
                                text: qsTr("Plugin not installed at %1").arg(backend.pluginPath)
                                color: win.danger
                                font.family: "monospace"
                                font.pixelSize: 9
                                wrapMode: Text.WrapAnywhere
                                textFormat: Text.PlainText
                            }
                        }

                        // -------------------------------------------------- status
                        Panel {
                            Layout.fillWidth: true
                            title: qsTr("Status")
                            hint: qsTr("live")

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 14

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 3

                                    Text {
                                        text: qsTr("Theme")
                                        color: win.faint
                                        font.pixelSize: 8
                                        font.letterSpacing: 1.2
                                        font.capitalization: Font.AllUppercase
                                        textFormat: Text.PlainText
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: win.statusValue(backend.theme)
                                        color: win.textColor
                                        font.pixelSize: 13
                                        elide: Text.ElideRight
                                        textFormat: Text.PlainText
                                    }
                                }

                                Rectangle {
                                    Layout.fillHeight: true
                                    Layout.topMargin: 2
                                    Layout.bottomMargin: 2
                                    width: 1
                                    color: "#23232b"
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 3

                                    Text {
                                        text: qsTr("Boot & login")
                                        color: win.faint
                                        font.pixelSize: 8
                                        font.letterSpacing: 1.2
                                        font.capitalization: Font.AllUppercase
                                        textFormat: Text.PlainText
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: backend.statusLoaded ? win.bootLabel(backend.boot) : "—"
                                        color: win.bootColor(backend.boot)
                                        font.pixelSize: 13
                                        elide: Text.ElideRight
                                        textFormat: Text.PlainText
                                    }
                                }

                                Rectangle {
                                    Layout.fillHeight: true
                                    Layout.topMargin: 2
                                    Layout.bottomMargin: 2
                                    width: 1
                                    color: "#23232b"
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 3

                                    Text {
                                        text: qsTr("Splash")
                                        color: win.faint
                                        font.pixelSize: 8
                                        font.letterSpacing: 1.2
                                        font.capitalization: Font.AllUppercase
                                        textFormat: Text.PlainText
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: win.statusValue(backend.plymouth)
                                        color: win.textColor
                                        font.pixelSize: 13
                                        elide: Text.ElideRight
                                        textFormat: Text.PlainText
                                    }
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Login and bootloader visuals only change after you log out and restart.")
                                color: win.dim
                                font.pixelSize: 10
                                wrapMode: Text.WordWrap
                                textFormat: Text.PlainText
                            }

                            Text {
                                Layout.fillWidth: true
                                visible: backend.statusError.length > 0
                                text: backend.statusError
                                color: win.danger
                                font.pixelSize: 10
                                wrapMode: Text.Wrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                                textFormat: Text.PlainText
                            }
                        }

                        // -------------------------------------------- boot theming
                        Panel {
                            Layout.fillWidth: true
                            title: qsTr("Boot theming")
                            hint: qsTr("privileged")

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                BootLayer {
                                    Layout.fillWidth: true
                                    label: qsTr("Login screen")
                                    state: backend.statusLoaded ? backend.boot : ""
                                }
                                BootLayer {
                                    Layout.fillWidth: true
                                    label: qsTr("Boot splash")
                                    state: backend.statusLoaded ? backend.boot : ""
                                }
                                BootLayer {
                                    Layout.fillWidth: true
                                    label: qsTr("Bootloader")
                                    state: backend.statusLoaded ? backend.boot : ""
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Written to disk; they appear at the next logout or reboot. Republish completes a partial state.")
                                color: win.dim
                                font.pixelSize: 10
                                wrapMode: Text.WordWrap
                                textFormat: Text.PlainText
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                Text {
                                    Layout.fillWidth: true
                                    text: backend.statusLoaded ? win.bootNote(backend.boot)
                                                               : qsTr("Status unavailable.")
                                    color: win.faint
                                    font.pixelSize: 9
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                }
                                Button {
                                    id: republishButton
                                    text: qsTr("Republish")
                                    enabled: backend.pluginInstalled && !backend.busy
                                    implicitHeight: 32
                                    leftPadding: 18
                                    rightPadding: 18
                                    background: Rectangle {
                                        color: !republishButton.enabled ? "#24242c"
                                               : republishButton.pressed ? Qt.darker(win.accent, 1.18)
                                               : republishButton.hovered ? Qt.lighter(win.accent, 1.08)
                                                                         : win.accent
                                        radius: Math.min(4, theme.radius)
                                    }
                                    contentItem: Text {
                                        text: republishButton.text
                                        color: republishButton.enabled ? win.accentInk : win.faint
                                        font.pixelSize: 11
                                        font.weight: Font.DemiBold
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        textFormat: Text.PlainText
                                    }
                                    onClicked: backend.republish()
                                }
                            }
                        }

                        // ------------------------------------------------ commands
                        Panel {
                            Layout.fillWidth: true
                            title: qsTr("Commands")
                            hint: qsTr("read-only")

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3

                                Text {
                                    Layout.fillWidth: true
                                    text: "neon-mode status"
                                    color: "#9aa4b2"
                                    font.family: "monospace"
                                    font.pixelSize: 10
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: "neon-mode on|off [--user-only]"
                                    color: "#9aa4b2"
                                    font.family: "monospace"
                                    font.pixelSize: 10
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: "omarchy plugin list --json"
                                    color: "#9aa4b2"
                                    font.family: "monospace"
                                    font.pixelSize: 10
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Read when the window opens; a switch runs its command only when you flip it.")
                                color: win.faint
                                font.pixelSize: 9
                                wrapMode: Text.WordWrap
                                textFormat: Text.PlainText
                            }
                        }
                    }
                }

                // ----------------------------------------------------- plugins
                Panel {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumWidth: 330
                    title: qsTr("Plugins")
                    hint: win.pluginHint()

                    TextField {
                        id: filterField
                        Layout.fillWidth: true
                        placeholderText: qsTr("Filter by name, id or kind")
                        font.pixelSize: 12
                        selectByMouse: true
                        Material.roundedScale: theme.radius
                        Material.accent: win.accent
                        Keys.onEscapePressed: function (event) {
                            if (filterField.text.length > 0)
                                filterField.text = ""
                            else
                                filterField.focus = false
                            event.accepted = true
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: backend.pluginsError.length > 0
                        text: backend.pluginsError
                        color: win.danger
                        font.pixelSize: 10
                        wrapMode: Text.Wrap
                        maximumLineCount: 3
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        ListView {
                            id: pluginList
                            objectName: "pluginList"
                            anchors.fill: parent
                            clip: true
                            model: win.shownPlugins
                            ScrollBar.vertical: ScrollBar {
                                objectName: "pluginBar"
                                policy: ScrollBar.AsNeeded
                                width: 7
                            }
                            delegate: PluginRow {
                                width: pluginList.width
                                plugin: modelData
                                pending: backend.pendingPluginId === modelData.id
                                interactive: backend.omarchyAvailable && !backend.pluginBusy
                            }
                        }

                        ColumnLayout {
                            anchors.centerIn: parent
                            spacing: 8
                            visible: backend.pluginsLoading && !backend.pluginsLoaded

                            BusyIndicator {
                                Layout.alignment: Qt.AlignHCenter
                                running: visible
                                implicitWidth: 24
                                implicitHeight: 24
                                Material.accent: win.accent
                            }
                            Text {
                                text: qsTr("Reading plugins…")
                                color: win.faint
                                font.pixelSize: 11
                                textFormat: Text.PlainText
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            width: parent.width - 24
                            visible: backend.pluginsLoaded && backend.pluginsError.length === 0
                                     && win.shownPlugins.length === 0
                            text: filterField.text.trim().length > 0
                                  ? qsTr("No plugins match “%1”.").arg(filterField.text.trim().substring(0, 60))
                                  : qsTr("No shell plugins found.")
                            color: win.faint
                            font.pixelSize: 11
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            textFormat: Text.PlainText
                        }
                    }
                }
            }

            // ------------------------------------------------------------- footer
            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Keyboard: %1 quit · %2 refresh · %3 shortcuts").arg("Q").arg("R").arg("?")
                    color: win.faint
                    font.pixelSize: 9
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                Text {
                    text: "sri " + Qt.application.version
                    color: win.faint
                    font.pixelSize: 9
                    textFormat: Text.PlainText
                }
            }
        }

        ShortcutOverlay {
            anchors.fill: parent
            shown: win.helpVisible
            onDismissed: win.helpVisible = false
        }
    }

    // The switches mirror what the CLI reported. A click changes the switch
    // itself, so every finished status read writes the authoritative value
    // back; no switch is ever toggled by the app on startup.
    Connections {
        target: backend
        function onStatusChanged() {
            masterSwitch.checked = backend.enabled
            desktopSwitch.checked = backend.enabled
        }
    }

    Component.onCompleted: {
        masterSwitch.checked = backend.enabled
        desktopSwitch.checked = backend.enabled
    }
}
