import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import NicoOS.I18n 1.0

Rectangle {
    id: root
    anchors.fill: parent
    radius: 22
    color: Qt.rgba(0.02, 0.02, 0.02, 0.93)
    border.color: Qt.rgba(0.89, 0.15, 0.17, 0.10)
    border.width: 1
    focus: true
    Keys.onEscapePressed: surface.hideSurface()

    function profileName(p) {
        if (p === "performance") return I18n.t("controlcenter.profile_performance")
        if (p === "power-saver") return I18n.t("controlcenter.profile_power_saver")
        if (p === "balanced") return I18n.t("controlcenter.profile_balanced")
        return I18n.t("controlcenter.profile_unknown")
    }

    // Verde = aggiornata, ambra = aggiornamento disponibile, rosso = richiesto.
    function updateColor(value) {
        if (value === "updated") return "#4caf50"
        if (value === "available") return "#ffb300"
        if (value === "checking") return Qt.rgba(0.89, 0.15, 0.17, 0.55)
        return "#e3272b"
    }

    // ---- Elementi riutilizzabili -------------------------------------
    component RoundBtn: Rectangle {
        id: rb
        property string icon: ""
        property int size: 34
        property bool strong: false
        signal clicked()
        width: size
        height: size
        radius: size / 2
        color: rbTap.pressed ? Qt.rgba(0.89, 0.15, 0.17, 0.26)
                             : (rbHover.hovered ? Qt.rgba(0.89, 0.15, 0.17, 0.17) : Qt.rgba(0.89, 0.15, 0.17, strong ? 0.15 : 0.07))
        Behavior on color { ColorAnimation { duration: 120 } }
        IconGlyph { anchors.centerIn: parent; source: rb.icon; iconSize: Math.round(rb.size * 0.46) }
        HoverHandler { id: rbHover }
        TapHandler { id: rbTap; onTapped: rb.clicked() }
    }

    component GlassSlider: Slider {
        id: s
        implicitHeight: 22
        background: Rectangle {
            x: s.leftPadding
            y: s.topPadding + s.availableHeight / 2 - height / 2
            width: s.availableWidth
            height: 6
            radius: 3
            color: Qt.rgba(0.89, 0.15, 0.17, 0.14)
            Rectangle {
                width: s.visualPosition * parent.width
                height: parent.height
                radius: 3
                color: accentColor
            }
        }
        handle: Rectangle {
            x: s.leftPadding + s.visualPosition * (s.availableWidth - width)
            y: s.topPadding + s.availableHeight / 2 - height / 2
            width: s.pressed ? 20 : 16
            height: width
            radius: width / 2
            color: "#ff6b6b"
            Behavior on width { NumberAnimation { duration: 90 } }
        }
    }

    component ActionPill: Rectangle {
        id: pill
        property string label: ""
        property bool primary: false
        property bool buttonEnabled: true
        signal clicked()
        implicitHeight: 30
        implicitWidth: pillText.implicitWidth + 28
        radius: 15
        opacity: buttonEnabled ? 1.0 : 0.35
        color: primary
               ? (pillTap.pressed ? Qt.rgba(0.89, 0.15, 0.17, 0.44)
                                  : (pillHover.hovered ? Qt.rgba(0.89, 0.15, 0.17, 0.34)
                                                       : Qt.rgba(0.89, 0.15, 0.17, 0.24)))
               : (pillTap.pressed ? Qt.rgba(0.89, 0.15, 0.17, 0.22)
                                  : (pillHover.hovered ? Qt.rgba(0.89, 0.15, 0.17, 0.14)
                                                       : Qt.rgba(0.89, 0.15, 0.17, 0.07)))
        border.width: 1
        border.color: primary ? Qt.rgba(0.89, 0.15, 0.17, 0.58)
                              : Qt.rgba(0.89, 0.15, 0.17, 0.14)
        Behavior on color { ColorAnimation { duration: 120 } }
        Text {
            id: pillText
            anchors.centerIn: parent
            text: pill.label
            color: pill.primary ? "#ffb3b5" : "#e3272b"
            font.pixelSize: 11
            font.weight: Font.DemiBold
        }
        HoverHandler { id: pillHover }
        TapHandler { id: pillTap; enabled: pill.buttonEnabled; onTapped: pill.clicked() }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        anchors.margins: 16
        contentWidth: width
        contentHeight: col.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: col
            width: flick.width
            spacing: 12

            // ---- Intestazione ---------------------------------------
            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: I18n.t("controlcenter.title")
                    color: "#e3272b"
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    Layout.fillWidth: true
                }
                RoundBtn { icon: "qrc:/nicoos/icons/close.svg"; size: 28; onClicked: surface.hideSurface() }
            }

            // ---- Media ----------------------------------------------
            Rectangle {
                visible: media.hasPlayer
                Layout.fillWidth: true
                Layout.preferredHeight: 78
                radius: 16
                color: Qt.rgba(0.89, 0.15, 0.17, 0.06)

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text {
                            Layout.fillWidth: true
                            text: media.title.length > 0 ? media.title : I18n.t("controlcenter.playing")
                            color: "#e3272b"
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            text: media.artist
                            color: Qt.rgba(0.89, 0.15, 0.17, 0.6)
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                    }
                    RowLayout {
                        spacing: 6
                        RoundBtn { icon: "qrc:/nicoos/icons/prev.svg"; onClicked: media.previous() }
                        RoundBtn {
                            icon: media.playing ? "qrc:/nicoos/icons/pause.svg" : "qrc:/nicoos/icons/play.svg"
                            size: 40
                            strong: true
                            onClicked: media.playPause()
                        }
                        RoundBtn { icon: "qrc:/nicoos/icons/next.svg"; onClicked: media.next() }
                    }
                }
            }

            // ---- Riquadri rapidi ------------------------------------
            GridLayout {
                Layout.fillWidth: true
                columns: 3
                rowSpacing: 8
                columnSpacing: 8

                Tile {
                    icon: "qrc:/nicoos/icons/bell-off.svg"
                    label: I18n.t("controlcenter.dnd")
                    active: quick.doNotDisturb
                    onClicked: quick.toggleDoNotDisturb()
                }
                Tile {
                    icon: "qrc:/nicoos/icons/moon.svg"
                    label: I18n.t("controlcenter.nightlight")
                    active: quick.nightLight
                    tileEnabled: quick.hasNightLight
                    onClicked: quick.toggleNightLight()
                }
                Tile {
                    icon: "qrc:/nicoos/icons/coffee.svg"
                    label: I18n.t("controlcenter.caffeine")
                    active: quick.caffeine
                    tileEnabled: quick.hasCaffeine
                    onClicked: quick.toggleCaffeine()
                }
                Tile {
                    icon: "qrc:/nicoos/icons/bolt.svg"
                    label: root.profileName(quick.powerProfile)
                    active: quick.powerProfile === "performance"
                    tileEnabled: quick.hasProfiles
                    onClicked: quick.cycleProfile()
                }
                Tile {
                    icon: "qrc:/nicoos/icons/record.svg"
                    label: I18n.t(quick.recording ? "controlcenter.stop" : "controlcenter.record")
                    active: quick.recording
                    tileEnabled: quick.hasRecorder
                    onClicked: quick.toggleRecording()
                }
                Tile {
                    icon: "qrc:/nicoos/icons/area.svg"
                    label: I18n.t("controlcenter.screenshot_area")
                    tileEnabled: quick.hasScreenshot
                    onClicked: quick.screenshot(true)
                }
                Tile {
                    icon: "qrc:/nicoos/icons/screen.svg"
                    label: I18n.t("controlcenter.screenshot_full")
                    tileEnabled: quick.hasScreenshot
                    onClicked: quick.screenshot(false)
                }
                Tile {
                    icon: "qrc:/nicoos/icons/image.svg"
                    label: I18n.t("controlcenter.wallpapers")
                    onClicked: shell.toggle("wallpapers")
                }
                Tile {
                    icon: "qrc:/nicoos/icons/clipboard.svg"
                    label: I18n.t("controlcenter.clipboard")
                    onClicked: shell.toggle("clipboard")
                }
                Tile {
                    icon: "qrc:/nicoos/icons/update.svg"
                    label: I18n.t("update.title")
                    active: updater.updateAvailable || updater.updateRequired
                    onClicked: shell.toggle("updates")
                }
            }

            // ---- Rete (si espande nell'elenco Wi-Fi) -----------------
            Rectangle {
                id: netCard
                property bool expanded: false
                property string pendingSsid: ""
                readonly property real listH: Math.min(6, wifi.count) * 42
                property real cardH: expanded
                    ? 62 + listH + (wifi.count === 0 ? 40 : 0) + (pendingSsid.length > 0 ? 52 : 0) + 8
                    : 62
                Behavior on cardH { NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }

                Layout.fillWidth: true
                Layout.preferredHeight: cardH
                radius: 16
                color: Qt.rgba(0.89, 0.15, 0.17, 0.06)
                clip: true

                Item {
                    id: netHead
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 62

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 12
                        IconGlyph {
                            source: networkClient.connected ? "qrc:/nicoos/icons/network-wifi.svg"
                                                            : "qrc:/nicoos/icons/network-off.svg"
                            iconSize: 20
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Text {
                                Layout.fillWidth: true
                                text: networkClient.connected ? networkClient.ssid : I18n.t("controlcenter.not_connected")
                                color: "#e3272b"
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }
                            Text {
                                text: networkClient.kindLabel
                                color: Qt.rgba(0.89, 0.15, 0.17, 0.55)
                                font.pixelSize: 11
                            }
                        }
                        IconGlyph {
                            source: "qrc:/nicoos/icons/chevron-down.svg"
                            iconSize: 16
                            rotation: netCard.expanded ? 180 : 0
                            Behavior on rotation { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
                        }
                    }
                    TapHandler {
                        onTapped: {
                            netCard.expanded = !netCard.expanded
                            if (netCard.expanded) wifi.scan()
                        }
                    }
                }

                ListView {
                    id: wifiList
                    anchors.top: netHead.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    height: netCard.listH
                    visible: netCard.expanded
                    interactive: false
                    clip: true
                    model: wifi

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 40
                        radius: 10
                        color: wifiHover.hovered ? Qt.rgba(0.89, 0.15, 0.17, 0.09) : "transparent"
                        Behavior on color { ColorAnimation { duration: 110 } }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 10
                            IconGlyph {
                                source: secure ? "qrc:/nicoos/icons/wifi-lock.svg" : "qrc:/nicoos/icons/network-wifi.svg"
                                iconSize: 16
                                opacity: 0.4 + (strength / 100) * 0.6
                            }
                            Text {
                                Layout.fillWidth: true
                                text: ssid
                                color: "#e3272b"
                                font.pixelSize: 13
                                font.weight: active ? Font.DemiBold : Font.Normal
                                elide: Text.ElideRight
                            }
                            IconGlyph {
                                visible: active
                                source: "qrc:/nicoos/icons/check.svg"
                                tint: accentColor
                                iconSize: 14
                            }
                        }
                        HoverHandler { id: wifiHover }
                        TapHandler {
                            onTapped: {
                                if (!active) {
                                    netCard.pendingSsid = ""
                                    wifi.connectTo(ssid)
                                }
                            }
                        }
                    }
                }

                Text {
                    visible: netCard.expanded && wifi.count === 0
                    anchors.top: netHead.bottom
                    anchors.topMargin: 8
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: !wifi.available ? I18n.t("controlcenter.nmcli_missing")
                                          : (wifi.busy ? I18n.t("controlcenter.scanning")
                                                       : I18n.t("controlcenter.no_networks"))
                    color: Qt.rgba(0.89, 0.15, 0.17, 0.5)
                    font.pixelSize: 12
                }

                Rectangle {
                    id: pwBox
                    visible: netCard.expanded && netCard.pendingSsid.length > 0
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: 8
                    height: 40
                    radius: 10
                    color: Qt.rgba(0.89, 0.15, 0.17, 0.09)

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 6
                        spacing: 8
                        TextInput {
                            id: pwInput
                            Layout.fillWidth: true
                            color: "#e3272b"
                            font.pixelSize: 13
                            echoMode: TextInput.Password
                            verticalAlignment: TextInput.AlignVCenter
                            onAccepted: {
                                wifi.connectWithPassword(netCard.pendingSsid, text)
                                text = ""
                                netCard.pendingSsid = ""
                            }
                            Text {
                                visible: pwInput.text.length === 0
                                anchors.verticalCenter: parent.verticalCenter
                                text: I18n.t("controlcenter.password") + " " + netCard.pendingSsid
                                color: Qt.rgba(0.89, 0.15, 0.17, 0.4)
                                font.pixelSize: 13
                            }
                        }
                        RoundBtn { icon: "qrc:/nicoos/icons/check.svg"; size: 28; onClicked: pwInput.accepted() }
                    }
                }

                Connections {
                    target: wifi
                    function onPasswordRequired(ssid) {
                        netCard.pendingSsid = ssid
                        pwInput.forceActiveFocus()
                    }
                }
            }

            // ---- Volume ------------------------------------------------
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 76
                radius: 16
                color: Qt.rgba(0.89, 0.15, 0.17, 0.06)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 6
                    RowLayout {
                        spacing: 10
                        RoundBtn {
                            icon: audioClient.muted ? "qrc:/nicoos/icons/audio-muted.svg" : "qrc:/nicoos/icons/audio-on.svg"
                            size: 28
                            onClicked: audioClient.toggleMute()
                        }
                        Text { text: I18n.t("controlcenter.volume"); color: "#e3272b"; font.pixelSize: 13; Layout.fillWidth: true }
                        Text {
                            text: audioClient.muted ? I18n.t("controlcenter.muted") : audioClient.volume + "%"
                            color: accentColor
                            font.pixelSize: 12
                        }
                    }
                    GlassSlider {
                        id: volumeSlider
                        objectName: "volumeSlider"
                        Layout.fillWidth: true
                        from: 0
                        to: 100
                        onMoved: audioClient.setVolume(Math.round(value))
                    }
                    // Segue il volume reale, ma non combatte mai con il dito
                    // dell'utente.
                    Binding {
                        target: volumeSlider
                        property: "value"
                        value: audioClient.volume
                        when: !volumeSlider.pressed
                    }
                }
            }

            // ---- Luminosita' -----------------------------------------
            Rectangle {
                visible: brightnessClient.available
                Layout.fillWidth: true
                Layout.preferredHeight: 76
                radius: 16
                color: Qt.rgba(0.89, 0.15, 0.17, 0.06)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 6
                    RowLayout {
                        spacing: 10
                        IconGlyph { source: "qrc:/nicoos/icons/brightness.svg"; iconSize: 18 }
                        Text { text: I18n.t("controlcenter.brightness"); color: "#e3272b"; font.pixelSize: 13; Layout.fillWidth: true }
                        Text { text: brightnessClient.brightnessPercent + "%"; color: accentColor; font.pixelSize: 12 }
                    }
                    GlassSlider {
                        id: brightnessSlider
                        objectName: "brightnessSlider"
                        Layout.fillWidth: true
                        from: 1
                        to: 100
                        onMoved: brightnessClient.setBrightnessPercent(Math.round(value))
                    }
                    Binding {
                        target: brightnessSlider
                        property: "value"
                        value: brightnessClient.brightnessPercent
                        when: !brightnessSlider.pressed
                    }
                }
            }

            // ---- Bluetooth -------------------------------------------
            Rectangle {
                visible: bluetoothClient.available
                Layout.fillWidth: true
                Layout.preferredHeight: 56
                radius: 16
                color: Qt.rgba(0.89, 0.15, 0.17, 0.06)

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    spacing: 12
                    IconGlyph { source: "qrc:/nicoos/icons/bluetooth.svg"; iconSize: 18; opacity: bluetoothClient.powered ? 1.0 : 0.45 }
                    Text { text: I18n.t("controlcenter.bluetooth"); color: "#e3272b"; font.pixelSize: 13; Layout.fillWidth: true }
                    Switch {
                        checked: bluetoothClient.powered
                        onToggled: bluetoothClient.setPowered(checked)
                    }
                }
            }

            // ---- Aggiornamenti della shell ---------------------------
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 96
                radius: 16
                color: Qt.rgba(0.89, 0.15, 0.17, 0.06)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 9
                        Rectangle {
                            width: 10
                            height: 10
                            radius: 5
                            color: root.updateColor(updater.status)
                            Layout.alignment: Qt.AlignVCenter
                        }
                        Text {
                            Layout.fillWidth: true
                            text: updater.statusLabel
                            color: root.updateColor(updater.status)
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        ActionPill {
                            label: I18n.t("update.check")
                            buttonEnabled: !updater.busy
                            onClicked: updater.checkForUpdates()
                        }
                        ActionPill {
                            label: I18n.t("update.install")
                            primary: true
                            visible: updater.updateAvailable || updater.updateRequired
                            onClicked: shell.toggle("updates")
                        }
                        Item { Layout.fillWidth: true }
                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignRight
                            text: updater.latestVersion.length > 0
                                  ? I18n.t("update.versions", [updater.installedVersion, updater.latestVersion])
                                  : I18n.t("update.installed_only", [updater.installedVersion])
                            color: Qt.rgba(0.89, 0.15, 0.17, 0.5)
                            font.pixelSize: 10
                            elide: Text.ElideRight
                        }
                    }
                }
            }

            // ---- Sessione --------------------------------------------
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Tile {
                    Layout.preferredHeight: 58
                    icon: "qrc:/nicoos/icons/lock.svg"
                    label: I18n.t("controlcenter.lock")
                    onClicked: { surface.hideSurface(); powerActions.trigger("lock") }
                }
                Tile {
                    Layout.preferredHeight: 58
                    icon: "qrc:/nicoos/icons/sleep.svg"
                    label: I18n.t("controlcenter.suspend")
                    onClicked: { surface.hideSurface(); powerActions.trigger("suspend") }
                }
                Tile {
                    Layout.preferredHeight: 58
                    icon: "qrc:/nicoos/icons/power.svg"
                    label: I18n.t("controlcenter.power")
                    onClicked: shell.toggle("power")
                }
            }

            Item { Layout.preferredHeight: 4 }
        }
    }
}
