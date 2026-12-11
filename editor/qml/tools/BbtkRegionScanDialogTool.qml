import QtQuick
import "../dialogs"

BbtkRegionScanDialog {
    required property var environment
    settings: environment.prefs
    onClosed: Qt.callLater(() => environment.regionScanLoader.active = false)
}
