pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import AutoClicker as AC

Rectangle {
    id: root
    readonly property int contentMargin: 12
    implicitHeight: contentLayout.implicitHeight + (root.contentMargin * 2)
    height: root.implicitHeight
    color: "#2d2d2d"
    radius: 10
    border.color: root.isActive ? root.statusColor : "#444444"
    border.width: root.isActive ? 3 : 1

    // Simply making these 'required' allows ListView to map them automatically!
    required property int profileId
    required property string targetButton
    required property int targetButtonCode
    required property string keybind
    required property int keybindCode
    required property double intervalSeconds
    required property bool randomIntervalEnabled
    required property double maxIntervalSeconds
    required property int mode
    required property bool isActive
    required property int clickMethod
    required property string targetWindowTitle
    required property int deliveryStatus
    readonly property int controlHeight: 36
    readonly property int labelHeight: 16
    readonly property int secondaryRowGap: root.randomIntervalEnabled ? 18 : 16
    readonly property bool windowScoped: root.clickMethod !== AC.ClickProfile.AnyWindow
    readonly property bool waitingForWindow: root.deliveryStatus === AC.ClickProfile.WaitingForWindow
    readonly property color statusColor: root.waitingForWindow ? "#e4ae53" : root.isActive ? "#4CAF50" : "#888888"
    readonly property bool canStart: root.targetButtonCode > 0 && (!root.windowScoped || root.targetWindowTitle !== "")

    function tr(key: string): string {
        return AC.TranslationManager.currentLanguage && AC.TranslationManager.textFor(key);
    }

    component KeyButton: Button {
        id: keyButton
        required property string value
        required property string prompt
        Layout.fillWidth: true
        Layout.preferredHeight: root.controlHeight
        text: value || prompt
        font.bold: value !== ""
        background: Rectangle {
            radius: 6
            color: keyButton.hovered ? "#3d5a80" : "#3a3a3a"
            border.color: keyButton.value ? "#5a9fd4" : "#555555"
            border.width: 2
        }
        contentItem: Label {
            text: keyButton.text
            color: keyButton.value ? "#ffffff" : "#aaaaaa"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }

    MouseArea {
        id: rootMA
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.NoButton
    }

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        radius: 10
        border.color: "#5a9fd4"
        border.width: rootMA.containsMouse ? 2 : 0
        Behavior on border.width {
            NumberAnimation {
                duration: 150
            }
        }
    }

    GridLayout {
        id: contentLayout
        anchors.fill: parent
        anchors.margins: root.contentMargin
        columns: 2
        columnSpacing: 12
        rowSpacing: 8

        // Status Bar
        Rectangle {
            Layout.rowSpan: 2
            Layout.fillHeight: true
            Layout.preferredWidth: 6
            color: root.isActive ? root.statusColor : "#555555"
            radius: 3
        }

        // Settings Columns
        RowLayout {
            Layout.fillWidth: true
            spacing: 16

            // Column 1: Target & Hotkey
            ColumnLayout {
                Layout.fillHeight: true
                Layout.preferredWidth: 140
                spacing: 2

                Text {
                    Layout.preferredHeight: root.labelHeight
                    text: AC.TranslationManager.currentLanguage && AC.TranslationManager.textFor("target_button")
                    font.pixelSize: 11
                    color: "#888888"
                    verticalAlignment: Text.AlignVCenter
                }
                KeyButton {
                    value: root.targetButton
                    prompt: root.tr("set_target")
                    onClicked: AC.AutoClickerController.startListeningForTarget(root.profileId)
                }

                Item {
                    Layout.preferredHeight: root.secondaryRowGap
                }

                Text {
                    Layout.preferredHeight: root.labelHeight
                    text: AC.TranslationManager.currentLanguage && AC.TranslationManager.textFor("keybind")
                    font.pixelSize: 11
                    color: "#888888"
                    verticalAlignment: Text.AlignVCenter
                }
                KeyButton {
                    value: root.keybind
                    prompt: root.tr("set_keybind")
                    onClicked: AC.AutoClickerController.startListeningForKeybind(root.profileId)
                }
            }

            // Column 2: Intervals
            ColumnLayout {
                Layout.fillHeight: true
                Layout.preferredWidth: 150
                spacing: 2

                Text {
                    Layout.preferredHeight: root.labelHeight
                    text: root.tr(root.randomIntervalEnabled ? "min_frequency_sec" : "frequency_sec")
                    ToolTip.visible: intervalHover.hovered
                    ToolTip.text: root.tr("cps").arg((1 / root.intervalSeconds).toFixed(2))
                    HoverHandler { id: intervalHover }
                    font.pixelSize: 11
                    color: "#888888"
                    verticalAlignment: Text.AlignVCenter
                }
                IntervalField {
                    Layout.fillWidth: true
                    seconds: root.intervalSeconds
                    onEdited: value => AC.AutoClickerController.setIntervalSeconds(root.profileId, value)
                }

                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(root.secondaryRowGap, randomRow.implicitHeight)

                    RowLayout {
                        id: randomRow
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.right: parent.right
                        spacing: 6

                        Rectangle {
                            Layout.preferredWidth: 14
                            Layout.preferredHeight: 14
                            radius: 3
                            color: root.randomIntervalEnabled ? "#4CAF50" : "#2f2f2f"
                            border.color: root.randomIntervalEnabled ? "#4CAF50" : "#666666"

                            Text {
                                anchors.centerIn: parent
                                text: root.randomIntervalEnabled ? "v" : ""
                                font.pixelSize: 9
                                color: "#ffffff"
                            }
                        }

                        Text {
                            text: AC.TranslationManager.currentLanguage && AC.TranslationManager.textFor("random_frequency")
                            font.pixelSize: 11
                            color: "#bbbbbb"
                            Layout.fillWidth: true
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: AC.AutoClickerController.setRandomIntervalEnabled(root.profileId, !root.randomIntervalEnabled)
                    }
                }

                ColumnLayout {
                    visible: root.randomIntervalEnabled
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        Layout.preferredHeight: root.labelHeight
                        text: AC.TranslationManager.currentLanguage && AC.TranslationManager.textFor("max_frequency_sec")
                        font.pixelSize: 11
                        color: "#888888"
                        verticalAlignment: Text.AlignVCenter
                    }
                    IntervalField {
                        Layout.fillWidth: true
                        seconds: root.maxIntervalSeconds
                        minimum: root.intervalSeconds
                        onEdited: value => AC.AutoClickerController.setMaxIntervalSeconds(root.profileId, value)
                    }
                }
            }

            // Column 3: Mode & Control
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 2

                Text {
                    text: AC.TranslationManager.currentLanguage && AC.TranslationManager.textFor("mode")
                    font.pixelSize: 11
                    color: "#888888"
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 36
                    spacing: 4
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: root.mode === 0 ? "#4CAF50" : (tglModeArea.containsMouse ? "#3a3a3a" : "#2a2a2a")
                        radius: 6

                        Text {
                            anchors.centerIn: parent
                            text: AC.TranslationManager.currentLanguage && AC.TranslationManager.textFor("toggle")
                            font.pixelSize: 11
                            color: root.mode === 0 ? "#ffffff" : "#aaaaaa"
                        }

                        MouseArea {
                            id: tglModeArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: AC.AutoClickerController.setMode(root.profileId, 0)
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: root.mode === 1 ? "#4CAF50" : (hldModeArea.containsMouse ? "#3a3a3a" : "#2a2a2a")
                        radius: 6

                        Text {
                            anchors.centerIn: parent
                            text: AC.TranslationManager.currentLanguage && AC.TranslationManager.textFor("hold")
                            font.pixelSize: 11
                            color: root.mode === 1 ? "#ffffff" : "#aaaaaa"
                        }

                        MouseArea {
                            id: hldModeArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: AC.AutoClickerController.setMode(root.profileId, 1)
                        }
                    }
                }

                Item {
                    Layout.fillHeight: true
                }

                // Action Row
                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 40
                    spacing: 6

                    // Status Text
                    Item {
                        Layout.preferredWidth: 72
                        Layout.fillHeight: true

                        ColumnLayout {
                            anchors.centerIn: parent
                            width: parent.width
                            spacing: 1

                            Rectangle {
                                Layout.preferredWidth: 8
                                Layout.preferredHeight: 8
                                radius: 4
                                color: root.statusColor
                                Layout.alignment: Qt.AlignHCenter


                            }
                            Text {
                                text: root.tr(root.waitingForWindow ? "waiting_for_window" : root.isActive ? "active" : "inactive")
                                font.pixelSize: 9
                                font.bold: true
                                color: root.statusColor
                                Layout.alignment: Qt.AlignHCenter
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                horizontalAlignment: Text.AlignHCenter
                            }
                        }
                    }

                    // Start/Stop Button
                    Rectangle {
                        id: startStopBtnRect
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumWidth: 80
                        color: root.mode === 1 ? "#4a4a4a" : (root.isActive ? "#cc4444" : (tglBtnArea.containsMouse ? "#45a049" : "#4CAF50"))
                        radius: 8
                        opacity: tglBtnArea.enabled ? 1.0 : 0.7

                        Text {
                            anchors.centerIn: parent
                            text: root.mode === 1 ? (AC.TranslationManager.currentLanguage && AC.TranslationManager.textFor("use_key")) : (root.isActive ? (AC.TranslationManager.currentLanguage && AC.TranslationManager.textFor("stop")) : (AC.TranslationManager.currentLanguage && AC.TranslationManager.textFor("start")))
                            font.pixelSize: 12
                            font.bold: true
                            color: "#ffffff"
                            elide: Text.ElideRight
                            width: startStopBtnRect.width - 10
                            horizontalAlignment: Text.AlignHCenter
                        }
                        MouseArea {
                            id: tglBtnArea
                            anchors.fill: parent
                            hoverEnabled: true
                            enabled: root.mode === 0 && (root.isActive || root.canStart)
                            onClicked: AC.AutoClickerController.toggleProfile(root.profileId)
                        }
                    }

                    // Delete Button
                    Item {
                        Layout.preferredWidth: 72
                        Layout.fillHeight: true

                        Rectangle {
                            width: 38
                            height: 38
                            anchors.centerIn: parent
                            color: delBtnArea.containsMouse ? "#cc4444" : "#883333"
                            radius: 8

                            Text {
                                anchors.centerIn: parent
                                text: "✕"
                                font.pixelSize: 16
                                color: "#ffffff"
                            }
                            MouseArea {
                                id: delBtnArea
                                anchors.fill: parent
                                hoverEnabled: true
                                onClicked: AC.AutoClickerController.removeProfile(root.profileId)
                            }
                        }
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: root.tr("click_method")
                    color: "#bbbbbb"
                }
                ComboBox {
                    id: methodSelector
                    model: [
                        { "name": root.tr("any_window"), "method": AC.ClickProfile.AnyWindow },
                        { "name": "SendInput", "method": AC.ClickProfile.SendInputWindow },
                        { "name": "PostMessageW", "method": AC.ClickProfile.PostMessageWindow }
                    ]
                    textRole: "name"
                    valueRole: "method"
                    currentValue: root.clickMethod
                    onActivated: AC.AutoClickerController.setClickMethod(root.profileId, methodSelector.currentValue)
                }
                Button {
                    visible: root.windowScoped
                    text: root.tr("pick_window")
                    onClicked: AC.AutoClickerController.startPickingWindow(root.profileId)
                }
                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    text: !root.windowScoped ? "" : root.targetWindowTitle || root.tr("no_window_selected")
                    color: "#dddddd"
                    ToolTip.visible: root.windowScoped && windowTitleHover.hovered && root.targetWindowTitle !== ""
                    ToolTip.text: root.targetWindowTitle
                    HoverHandler { id: windowTitleHover }
                }
                Button {
                    text: root.tr("duplicate")
                    onClicked: AC.AutoClickerController.duplicateProfile(root.profileId)
                }
            }

            Label {
                visible: root.windowScoped
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#bbbbbb"
                text: root.tr(root.clickMethod === AC.ClickProfile.SendInputWindow
                              ? "send_input_details" : "post_message_details")
            }

            Label {
                visible: root.deliveryStatus === AC.ClickProfile.InputFailed
                    || root.deliveryStatus === AC.ClickProfile.WindowUnavailable
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#e4ae53"
                text: root.tr(root.deliveryStatus === AC.ClickProfile.WindowUnavailable
                              ? "window_unavailable" : "input_failed")
            }
        }
    }


}
