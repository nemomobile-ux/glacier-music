// SPDX-FileCopyrightText: 2026 Nemo Mobile contributors
// SPDX-License-Identifier: LGPL-2.0-or-later

import QtQuick
import QtTest

import Nemo

import "../src/qml/components"

// Theme icons are white files: the player buttons ask for them in the text color, so they show in a light theme
Item {
    id: root
    width: 360
    height: 100

    Component {
        id: controlsComponent
        ControlsArea {
            width: 360
        }
    }

    TestCase {
        name: "ControlsArea"
        when: windowShown

        // The Image children that show a theme icon
        function themeIcons(item) {
            let found = []
            for (const child of item.children) {
                if (child.source !== undefined && child.source.toString().startsWith("image://theme/")) {
                    found.push(child)
                }
                found = found.concat(themeIcons(child))
            }
            return found
        }

        function test_iconsInTextColor() {
            const controls = createTemporaryObject(controlsComponent, root)
            const icons = themeIcons(controls)
            compare(icons.length, 5)
            for (const icon of icons) {
                verify(icon.source.toString().endsWith("?" + Theme.textColor), icon.source)
            }
        }
    }
}
