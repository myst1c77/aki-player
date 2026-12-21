import QtQuick
import QtQuick.Controls

CheckBox {
    id: box
    padding: 0
    implicitHeight: 32
    spacing: 11
    opacity: enabled ? 1 : .4
    hoverEnabled: true
    indicator: Rectangle {
        implicitWidth: 20
        implicitHeight: 20
        x: 0
        y: (box.height - height) / 2
        radius: 6
        color: box.checked ? "#ff8568" : box.hovered ? "#393842" : "#101017"
        border.width: box.visualFocus ? 2 : 1
        border.color: box.visualFocus ? "white" : box.checked ? "#ff8667" : box.hovered ? "#a5a3b3" : "#666572"
        Glyph {
            anchors.centerIn: parent
            name: "check"
            size: 16
            color: "#211514"
            visible: box.checked
        }
    }
    contentItem: Txt {
        leftPadding: box.indicator.width + box.spacing
        text: box.text
        font.pixelSize: 14
        font.weight: Font.Medium
        color: "#e4e3ec"
    }
    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }
}
