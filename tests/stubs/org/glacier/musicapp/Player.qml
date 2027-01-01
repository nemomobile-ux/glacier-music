// SPDX-FileCopyrightText: 2026 Nemo Mobile contributors
// SPDX-License-Identifier: LGPL-2.0-or-later
pragma Singleton

import QtQuick

// The properties of GlacierMusicPlayer that the tested components read
QtObject {
    property int state: 0
    property bool hasBack: false
    property bool hasForward: false
    property int volume: 50
}
