/*
* Audacity: A Digital Audio Editor
*/
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

import Muse.Ui
import Muse.UiComponents

import Audacity.ProjectScene

Item {
    id: root

    property alias navigationSection: navPanel.section
    property alias navigationOrderStart: navPanel.order

    NavigationPanel {
        id: navPanel
        name: "ImageViewerPanel"
        direction: NavigationPanel.Horizontal
        enabled: root.enabled && root.visible
    }

    ImageViewerModel {
        id: imageModel
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            color: ui.theme.backgroundSecondaryColor

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 8

                StyledDropdown {
                    id: trackDropdown
                    implicitWidth: 130
                    visible: imageModel.trackList.length > 0
                    model: imageModel.trackList
                    currentIndex: indexOfValue(imageModel.selectedTrackIndex)

                    navigation.panel: navPanel
                    navigation.order: 0

                    onActivated: function (index, value) {
                        imageModel.selectedTrackIndex = value
                    }
                }

                StyledTextLabel {
                    text: qsTrc("projectscene", "Width")
                }

                IncrementalPropertyControl {
                    implicitWidth: 84
                    minValue: 1
                    maxValue: 16384
                    decimals: 0
                    step: 1
                    currentValue: imageModel.imageWidth

                    navigation.panel: navPanel
                    navigation.order: 1

                    onValueEdited: function (newValue) {
                        imageModel.imageWidth = Math.round(newValue)
                    }
                }

                FlatButton {
                    text: qsTrc("projectscene", "Auto")
                    implicitHeight: 24
                    navigation.panel: navPanel
                    navigation.order: 2

                    onClicked: {
                        imageModel.autoSquareWidth()
                    }
                }

                StyledTextLabel {
                    text: qsTrc("projectscene", "Height")
                }

                IncrementalPropertyControl {
                    implicitWidth: 84
                    minValue: 0
                    maxValue: 16384
                    decimals: 0
                    step: 1
                    currentValue: imageModel.heightOverride

                    navigation.panel: navPanel
                    navigation.order: 3

                    onValueEdited: function (newValue) {
                        imageModel.heightOverride = Math.round(newValue)
                    }
                }

                StyledTextLabel {
                    text: qsTrc("projectscene", "Offset")
                }

                IncrementalPropertyControl {
                    implicitWidth: 84
                    minValue: 0
                    maxValue: 10000000
                    decimals: 0
                    step: 1
                    currentValue: imageModel.byteOffset

                    navigation.panel: navPanel
                    navigation.order: 3

                    onValueEdited: function (newValue) {
                        imageModel.byteOffset = Math.round(newValue)
                    }
                }

                StyledDropdown {
                    implicitWidth: 124
                    model: imageModel.pixelFormatList
                    currentIndex: indexOfValue(imageModel.pixelFormat)

                    navigation.panel: navPanel
                    navigation.order: 4

                    onActivated: function (index, value) {
                        imageModel.pixelFormat = value
                    }
                }

                StyledDropdown {
                    implicitWidth: 120
                    model: imageModel.sampleFormatList
                    currentIndex: indexOfValue(imageModel.sampleFormat)

                    navigation.panel: navPanel
                    navigation.order: 5

                    onActivated: function (index, value) {
                        imageModel.sampleFormat = value
                    }
                }

                CheckBox {
                    text: qsTrc("projectscene", "BE")
                    checked: imageModel.bigEndian

                    navigation.panel: navPanel
                    navigation.order: 6

                    onClicked: {
                        imageModel.bigEndian = !imageModel.bigEndian
                    }
                }

                CheckBox {
                    text: qsTrc("projectscene", "Interleave")
                    checked: imageModel.interleaveChannels

                    navigation.panel: navPanel
                    navigation.order: 6

                    onClicked: {
                        imageModel.interleaveChannels = !imageModel.interleaveChannels
                    }
                }

                CheckBox {
                    text: qsTrc("projectscene", "Fit")
                    checked: canvas.fitToView

                    navigation.panel: navPanel
                    navigation.order: 7

                    onClicked: {
                        canvas.fitToView = !canvas.fitToView
                        if (canvas.fitToView) {
                            canvas.resetView()
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true
                }

                StyledTextLabel {
                    text: imageModel.statusText
                    opacity: 0.75
                }

                FlatButton {
                    text: qsTrc("projectscene", "Save Image…")
                    implicitHeight: 24
                    enabled: imageModel.hasImage
                    navigation.panel: navPanel
                    navigation.order: 8

                    onClicked: {
                        imageModel.saveImage()
                    }
                }
            }
        }

        SeparatorLine {
            Layout.fillWidth: true
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: ui.theme.backgroundPrimaryColor
            clip: true

            ImageViewerCanvas {
                id: canvas
                anchors.fill: parent
                model: imageModel
            }

            StyledTextLabel {
                anchors.centerIn: parent
                visible: !imageModel.hasImage
                text: qsTrc("projectscene", "Import audio or a raw image file to view it as an image")
                opacity: 0.6
            }

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton

                property real lastX: 0
                property real lastY: 0

                onPressed: function (mouse) {
                    lastX = mouse.x
                    lastY = mouse.y
                }

                onPositionChanged: function (mouse) {
                    if (pressed && !canvas.fitToView) {
                        canvas.panX += (mouse.x - lastX)
                        canvas.panY += (mouse.y - lastY)
                        lastX = mouse.x
                        lastY = mouse.y
                    }
                }

                onDoubleClicked: {
                    if (canvas.fitToView) {
                        canvas.fitToView = false
                        canvas.resetView()
                    } else {
                        canvas.fitToView = true
                        canvas.resetView()
                    }
                }

                onWheel: function (wheel) {
                    if (canvas.fitToView) {
                        canvas.fitToView = false
                    }
                    const factor = wheel.angleDelta.y > 0 ? 1.15 : (1.0 / 1.15)
                    canvas.zoom = canvas.zoom * factor
                }
            }
        }
    }
}
