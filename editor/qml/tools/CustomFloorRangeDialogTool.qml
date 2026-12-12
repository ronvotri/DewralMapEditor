import QtQuick
import "../dialogs"

CustomFloorRangeDialog {
    required property var environment
    mapCtrl: environment.workspace.mapView
    onClosed: Qt.callLater(() => environment.customFloorRangeLoader.active = false)
}
