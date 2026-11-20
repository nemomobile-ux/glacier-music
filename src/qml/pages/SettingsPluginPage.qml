/*
 * Copyright (C) 2021-2024 Chupligin Sergey <neochapay@gmail.com>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

import QtQuick
import QtQuick.Controls

import Nemo
import Nemo.Controls

Page {
    id: settingsPluginPage

    headerTools: HeaderToolsLayout {
        id: tools
        title: qsTr("Plugins")
        showBackButton: true;
    }

    property var plugins: (typeof toolPluginManager !== "undefined" && toolPluginManager) ? toolPluginManager.availablePlugins() : []
    property var activePlugin: null
    property real activeProgress: 0
    property string activeError: ""

    Label {
        anchors.centerIn: parent
        visible: plugins.length === 0
        text: qsTr("No optional plugins installed")
        color: Theme.textColor
        wrapMode: Text.WordWrap
        width: parent.width - Theme.itemSpacingLarge * 2
        horizontalAlignment: Text.AlignHCenter
    }

    Flickable {
        anchors.fill: parent
        contentHeight: pluginColumn.height + Theme.itemSpacingLarge * 2
        clip: true
        visible: plugins.length > 0

        Column {
            id: pluginColumn
            width: parent.width
            spacing: Theme.itemSpacingLarge
            anchors {
                top: parent.top
                topMargin: Theme.itemSpacingLarge
            }

            Repeater {
                model: settingsPluginPage.plugins
                delegate: Item {
                    width: pluginColumn.width
                    height: contentColumn.height + Theme.itemSpacingLarge

                    Column {
                        id: contentColumn
                        width: parent.width - Theme.itemSpacingLarge * 2
                        x: Theme.itemSpacingLarge
                        spacing: Theme.itemSpacingSmall

                        Label {
                            width: parent.width
                            text: modelData.name
                            color: Theme.textColor
                            font.pixelSize: Theme.fontSizeMedium
                            font.bold: true
                            wrapMode: Text.WordWrap
                        }

                        Label {
                            width: parent.width
                            text: modelData.description
                            color: Theme.textColor
                            font.pixelSize: Theme.fontSizeSmall
                            wrapMode: Text.WordWrap
                        }

                        Button {
                            width: parent.width
                            text: (settingsPluginPage.activePlugin === modelData)
                                  ? qsTr("Processing... %1%").arg(Math.round(settingsPluginPage.activeProgress * 100))
                                  : qsTr("Run normalization")
                            enabled: settingsPluginPage.activePlugin === null
                            onClicked: {
                                settingsPluginPage.activeError = ""
                                settingsPluginPage.activePlugin = modelData
                                settingsPluginPage.activeProgress = 0
                                modelData.run()
                            }
                        }
                    }

                    Connections {
                        target: modelData
                        function onProgressChanged(progress) {
                            if (settingsPluginPage.activePlugin === modelData) {
                                settingsPluginPage.activeProgress = progress
                            }
                        }
                        function onFinished() {
                            if (settingsPluginPage.activePlugin === modelData) {
                                settingsPluginPage.activePlugin = null
                                settingsPluginPage.activeProgress = 1
                            }
                        }
                        function onErrorOccurred(error) {
                            if (settingsPluginPage.activePlugin === modelData) {
                                settingsPluginPage.activePlugin = null
                            }
                            settingsPluginPage.activeError = error
                            console.warn("Tool plugin error:", error)
                        }
                    }
                }
            }

            Label {
                width: parent.width - Theme.itemSpacingLarge * 2
                x: Theme.itemSpacingLarge
                visible: settingsPluginPage.activeError !== ""
                text: settingsPluginPage.activeError
                color: Theme.textColor
                wrapMode: Text.WordWrap
            }
        }
    }
}
