pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import "../style"

DmeDialog {
    id: dialog
    required property var mapCtrl

    title: qsTranslate("Studio", "Custom Floor Range")
    width: 400
    property bool failed: false

    onOpened: {
        failed = false;
        const custom = mapCtrl.selectionFloors === 3;
        topField.value = custom ? mapCtrl.customSelectionTop : mapCtrl.floor;
        bottomField.value = custom ? mapCtrl.customSelectionBottom : mapCtrl.floor;
    }

    contentItem: ColumnLayout {
        spacing: 10
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: "#c9d1d9"
            text: qsTranslate("Studio", "Select the same X/Y area on every chosen floor. Smaller Z means a higher floor. Existing selection is cleared when the range changes.")
        }
        RowLayout {
            Layout.fillWidth: true
            Text { text: qsTranslate("Studio", "Z Start"); color: "#c9d1d9" }
            DmeSpinBox {
                id: topField
                objectName: "customFloorRangeTop"
                Layout.fillWidth: true
                from: 0; to: 15
                onValueModified: dialog.failed = false
            }
            Text { text: qsTranslate("Studio", "Z End"); color: "#c9d1d9" }
            DmeSpinBox {
                id: bottomField
                objectName: "customFloorRangeBottom"
                Layout.fillWidth: true
                from: 0; to: 15
                onValueModified: dialog.failed = false
            }
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: topField.value <= bottomField.value ? "#c9d1d9" : "#e57373"
            text: topField.value <= bottomField.value
                ? (bottomField.value - topField.value + 1) + " floor(s). Shift-drag a rectangle or use Lasso. Compensation is disabled in this mode."
                : "Z Start must be less than or equal to Z End."
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: "#c9d1d9"
            text: qsTranslate("Studio", "Ordinary Copy anchors whole-stack selections at Z Start. Paste on the destination's top floor. Existing paste rules still apply; this is not cross-profile Smart Paste.")
        }
        Text {
            Layout.fillWidth: true
            visible: dialog.failed
            wrapMode: Text.WordWrap
            color: "#e57373"
            text: qsTranslate("Studio", "Finish the current selection or paste operation before changing the range.")
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            DmeButton {
                text: qsTranslate("Studio", "Cancel")
                onClicked: dialog.reject()
            }
            DmeButton {
                objectName: "customFloorRangeApply"
                text: qsTranslate("Studio", "Apply")
                enabled: topField.value <= bottomField.value
                onClicked: {
                    if (dialog.mapCtrl.setCustomSelectionFloors(topField.value, bottomField.value)) {
                        dialog.mapCtrl.selectionMode = true;
                        dialog.accept();
                    } else dialog.failed = true;
                }
            }
        }
    }
}
