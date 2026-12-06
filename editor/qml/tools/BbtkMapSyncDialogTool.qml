import QtQuick
import Tibia 1.0
import "../dialogs"
BbtkMapSyncDialog {
    required property var environment
    settings: environment.prefs
    onClosed: Qt.callLater(() => environment.mapSyncLoader.active = false)
}
