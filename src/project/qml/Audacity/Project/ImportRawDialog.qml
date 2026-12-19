/*
* Audacity: A Digital Audio Editor
*/
import QtQuick
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents

StyledDialogView {
    id: root

    title: qsTrc("project", "Import Raw Data")

    contentWidth: 380
    contentHeight: 270

    resizable: false

    property int encodingValue: 0
    property bool bigEndianValue: false
    property int channelsValue: 2
    property int byteOffsetValue: 0
    property int sampleRateValue: 44100

    ColumnLayout {
        id: content
        anchors.fill: parent
        spacing: 0

        property NavigationPanel navigationPanel: NavigationPanel {
            name: "ImportRawPanel"
            direction: NavigationPanel.Vertical
            section: root.navigationSection
            order: 1
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 16
            columns: 2
            columnSpacing: 12
            rowSpacing: 10

            StyledTextLabel {
                text: qsTrc("project", "Encoding:")
                horizontalAlignment: Text.AlignLeft
            }

            StyledDropdown {
                Layout.fillWidth: true
                model: [
                    { text: qsTrc("project", "Unsigned 8-bit PCM"), value: 0 },
                    { text: qsTrc("project", "Signed 8-bit PCM"), value: 1 },
                    { text: qsTrc("project", "Signed 16-bit PCM"), value: 2 },
                    { text: qsTrc("project", "Signed 24-bit PCM"), value: 3 },
                    { text: qsTrc("project", "Signed 32-bit PCM"), value: 4 },
                    { text: qsTrc("project", "32-bit Float"), value: 5 },
                    { text: qsTrc("project", "U-Law (8-bit)"), value: 6 },
                    { text: qsTrc("project", "A-Law (8-bit)"), value: 7 }
                ]
                currentIndex: indexOfValue(root.encodingValue)
                navigation.panel: content.navigationPanel
                navigation.order: 0

                onActivated: function (index, value) {
                    root.encodingValue = value
                }
            }

            StyledTextLabel {
                text: qsTrc("project", "Byte order:")
                horizontalAlignment: Text.AlignLeft
            }

            StyledDropdown {
                Layout.fillWidth: true
                model: [
                    { text: qsTrc("project", "Little-endian"), value: false },
                    { text: qsTrc("project", "Big-endian"), value: true }
                ]
                currentIndex: indexOfValue(root.bigEndianValue)
                navigation.panel: content.navigationPanel
                navigation.order: 1

                onActivated: function (index, value) {
                    root.bigEndianValue = value
                }
            }

            StyledTextLabel {
                text: qsTrc("project", "Channels:")
                horizontalAlignment: Text.AlignLeft
            }

            StyledDropdown {
                Layout.fillWidth: true
                model: [
                    { text: qsTrc("project", "1 Channel (Mono)"), value: 1 },
                    { text: qsTrc("project", "2 Channels (Stereo)"), value: 2 }
                ]
                currentIndex: indexOfValue(root.channelsValue)
                navigation.panel: content.navigationPanel
                navigation.order: 2

                onActivated: function (index, value) {
                    root.channelsValue = value
                }
            }

            StyledTextLabel {
                text: qsTrc("project", "Start offset (bytes):")
                horizontalAlignment: Text.AlignLeft
            }

            IncrementalPropertyControl {
                Layout.fillWidth: true
                minValue: 0
                maxValue: 100000000
                decimals: 0
                step: 1
                currentValue: root.byteOffsetValue
                navigation.panel: content.navigationPanel
                navigation.order: 3

                onValueEdited: function (newValue) {
                    root.byteOffsetValue = Math.round(newValue)
                }
            }

            StyledTextLabel {
                text: qsTrc("project", "Sample rate (Hz):")
                horizontalAlignment: Text.AlignLeft
            }

            IncrementalPropertyControl {
                Layout.fillWidth: true
                minValue: 100
                maxValue: 384000
                decimals: 0
                step: 100
                currentValue: root.sampleRateValue
                navigation.panel: content.navigationPanel
                navigation.order: 4

                onValueEdited: function (newValue) {
                    root.sampleRateValue = Math.round(newValue)
                }
            }
        }

        ButtonBox {
            Layout.fillWidth: true
            Layout.margins: 12

            navigationPanel.section: root.navigationSection
            navigationPanel.order: 2

            FlatButton {
                text: qsTrc("global", "Cancel")
                buttonRole: ButtonBoxModel.RejectRole
                buttonId: ButtonBoxModel.Cancel
                isNarrow: true

                onClicked: {
                    root.hide()
                }
            }

            FlatButton {
                text: qsTrc("project", "Import")
                buttonRole: ButtonBoxModel.AcceptRole
                buttonId: ButtonBoxModel.CustomButton
                accentButton: true
                isNarrow: true

                onClicked: {
                    root.ret = {
                        errcode: 0,
                        value: {
                            encoding: root.encodingValue,
                            bigEndian: root.bigEndianValue,
                            channels: root.channelsValue,
                            byteOffset: root.byteOffsetValue,
                            sampleRate: root.sampleRateValue
                        }
                    }
                    root.hide()
                }
            }
        }
    }
}
