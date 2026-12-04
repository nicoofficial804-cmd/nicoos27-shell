import QtQuick
import QtQuick.Layouts
import NicoOS.I18n 1.0

// Aggiornamenti di NicoOS Shell. Il lavoro vero (GitHub, checksum, helper
// privilegiato, rollback) sta in nicoos::update::UpdateManager; qui c'è solo
// lo stato osservabile che quel manager espone.
Rectangle {
    id: root
    anchors.fill: parent
    radius: 22
    color: Qt.rgba(0.02, 0.02, 0.02, 0.93)
    border.color: Qt.rgba(0.89, 0.15, 0.17, 0.10)
    border.width: 1
    focus: true
    Keys.onEscapePressed: surface.hideSurface()

    // Stessi colori di stato ovunque nella shell: verde, ambra, rosso.
    function statusColor(value) {
        if (value === "updated") return "#4caf50"
        if (value === "available") return "#ffb300"
        if (value === "checking") return Qt.rgba(0.89, 0.15, 0.17, 0.55)
        return "#e3272b"
    }

    component RoundBtn: Rectangle {
        id: rb
        property string icon: ""
        property int size: 30
        signal clicked()
        width: size
        height: size
        radius: size / 2
        color: rbTap.pressed ? Qt.rgba(0.89, 0.15, 0.17, 0.26)
                             : (rbHover.hovered ? Qt.rgba(0.89, 0.15, 0.17, 0.17)
                                                : Qt.rgba(0.89, 0.15, 0.17, 0.07))
        Behavior on color { ColorAnimation { duration: 120 } }
        IconGlyph { anchors.centerIn: parent; source: rb.icon; iconSize: Math.round(rb.size * 0.46) }
        HoverHandler { id: rbHover }
        TapHandler { id: rbTap; onTapped: rb.clicked() }
    }

    component PillButton: Rectangle {
        id: pill
        property string label: ""
        property bool primary: false
        property bool buttonEnabled: true
        signal clicked()

        implicitHeight: 34
        implicitWidth: pillText.implicitWidth + 34
        radius: 17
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
            font.pixelSize: 12
            font.weight: Font.DemiBold
        }
        HoverHandler { id: pillHover }
        TapHandler { id: pillTap; enabled: pill.buttonEnabled; onTapped: pill.clicked() }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        anchors.margins: 18
        contentWidth: width
        contentHeight: column.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: column
            width: flick.width
            spacing: 11

            // ---- Intestazione ----------------------------------------
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text {
                    Layout.fillWidth: true
                    text: I18n.t("update.title")
                    color: "#e3272b"
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                }
                RoundBtn {
                    icon: "qrc:/nicoos/icons/close.svg"
                    size: 28
                    onClicked: surface.hideSurface()
                }
            }

            // ---- Stato, versioni -------------------------------------
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: statusColumn.implicitHeight + 28
                radius: 16
                color: Qt.rgba(0.89, 0.15, 0.17, 0.06)

                ColumnLayout {
                    id: statusColumn
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 7

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 9
                        Rectangle {
                            width: 10
                            height: 10
                            radius: 5
                            color: root.statusColor(updater.status)
                            Layout.alignment: Qt.AlignVCenter
                        }
                        Text {
                            Layout.fillWidth: true
                            text: updater.statusLabel
                            color: root.statusColor(updater.status)
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text {
                            text: I18n.t("update.installed")
                            color: Qt.rgba(0.89, 0.15, 0.17, 0.55)
                            font.pixelSize: 12
                        }
                        Text {
                            Layout.fillWidth: true
                            text: updater.installedVersion
                            color: "#e3272b"
                            font.pixelSize: 12
                            font.family: "monospace"
                            elide: Text.ElideRight
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text {
                            text: I18n.t("update.latest")
                            color: Qt.rgba(0.89, 0.15, 0.17, 0.55)
                            font.pixelSize: 12
                        }
                        Text {
                            Layout.fillWidth: true
                            text: updater.latestVersion.length > 0 ? updater.latestVersion : "\u2014"
                            color: "#e3272b"
                            font.pixelSize: 12
                            font.family: "monospace"
                            elide: Text.ElideRight
                        }
                    }

                    Text {
                        visible: updater.updateRequired
                        Layout.fillWidth: true
                        text: I18n.t("update.mandatory_hint")
                        color: "#ffb300"
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                    }
                }
            }

            // ---- Avanzamento -----------------------------------------
            Rectangle {
                visible: updater.busy
                Layout.fillWidth: true
                Layout.preferredHeight: 56
                radius: 16
                color: Qt.rgba(0.89, 0.15, 0.17, 0.06)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 8
                    Text {
                        Layout.fillWidth: true
                        text: updater.busyText
                        color: "#e3272b"
                        font.pixelSize: 12
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        height: 6
                        radius: 3
                        color: Qt.rgba(0.89, 0.15, 0.17, 0.14)
                        Rectangle {
                            width: parent.width * Math.max(0, Math.min(1, updater.progress / 100))
                            height: parent.height
                            radius: 3
                            color: accentColor
                            Behavior on width { NumberAnimation { duration: 160 } }
                        }
                    }
                }
            }

            // ---- Note di rilascio ------------------------------------
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: notesColumn.implicitHeight + 28
                radius: 16
                color: Qt.rgba(0.89, 0.15, 0.17, 0.04)

                ColumnLayout {
                    id: notesColumn
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 6
                    Text {
                        Layout.fillWidth: true
                        text: I18n.t("update.notes")
                        color: "#e3272b"
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                    }
                    Text {
                        Layout.fillWidth: true
                        text: updater.releaseNotes.length > 0 ? updater.releaseNotes
                                                              : I18n.t("update.no_notes")
                        color: Qt.rgba(0.89, 0.15, 0.17, 0.72)
                        font.pixelSize: 12
                        lineHeight: 1.15
                        wrapMode: Text.WordWrap
                    }
                }
            }

            // ---- Errore ----------------------------------------------
            Rectangle {
                visible: updater.errorText.length > 0
                Layout.fillWidth: true
                Layout.preferredHeight: errorLabel.implicitHeight + 28
                radius: 16
                color: Qt.rgba(0.89, 0.15, 0.17, 0.10)
                border.width: 1
                border.color: Qt.rgba(0.89, 0.15, 0.17, 0.35)

                Text {
                    id: errorLabel
                    anchors.fill: parent
                    anchors.margins: 14
                    text: updater.errorText
                    color: "#ff8a8d"
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                }
            }

            // ---- Azioni ----------------------------------------------
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 2
                spacing: 8

                PillButton {
                    label: I18n.t("update.check")
                    buttonEnabled: !updater.busy
                    visible: !updater.busy
                    onClicked: updater.checkForUpdates()
                }
                PillButton {
                    label: I18n.t("update.install")
                    primary: true
                    visible: (updater.updateAvailable || updater.updateRequired) && !updater.busy
                    onClicked: updater.installUpdate()
                }
                PillButton {
                    label: I18n.t("update.cancel")
                    primary: true
                    visible: updater.busy
                    onClicked: updater.cancel()
                }
                Item { Layout.fillWidth: true }
                PillButton {
                    label: I18n.t("update.rollback")
                    visible: updater.canRollback && !updater.busy
                    onClicked: updater.rollback()
                }
            }

            // ---- Piede -----------------------------------------------
            Text {
                Layout.fillWidth: true
                text: I18n.t("update.last_checked", [updater.lastCheckedText])
                color: Qt.rgba(0.89, 0.15, 0.17, 0.4)
                font.pixelSize: 11
                elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                text: updater.autoCheck
                      ? I18n.t("update.auto_check", [updater.checkIntervalHours])
                      : I18n.t("update.auto_off")
                color: Qt.rgba(0.89, 0.15, 0.17, 0.4)
                font.pixelSize: 11
                wrapMode: Text.WordWrap
            }

            Item { Layout.preferredHeight: 4 }
        }
    }
}
