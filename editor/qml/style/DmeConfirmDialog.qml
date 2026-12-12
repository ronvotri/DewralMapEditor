import QtQuick
import Tibia 1.0

DmeDialog {
    id: root
    property string message: ""
    width: 340
    contentItem: Column {
        spacing: 14
        Text {
            width: parent.width
            text: root.message
            color: (((("#c0c0c0"))))
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 8
            DmeButton { text: qsTranslate("Studio", "Yes"); width: 90; variant: "primary"; onClicked: { root.accepted(); root.close(); } }
            DmeButton { text: qsTranslate("Studio", "Cancel"); width: 90; onClicked: root.close() }
        }
    }
}
