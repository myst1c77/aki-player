import QtQuick
import QtQuick.Controls

Button {
    id: b
    property string glyph: ""
    property string tip: ""
    property bool primary: false
    property bool soft: false
    property bool outlined: false
    property bool chosen: false
    property int roundness: 12
    property int symbolSize: 20
    property color ink: primary ? "#211414" : chosen ? "#ff947a" : "#fcfaff"
    property color rest: primary ? "#ff8062" : chosen ? "#38232a" : soft ? "#aa17171f" : "transparent"
    property color hoveredBg: primary ? "#ff997b" : soft ? "#ef353541" : "#26ffffff"
    hoverEnabled: true
    implicitHeight: 42
    implicitWidth: text.length ? contentItem.implicitWidth + 32 : 42
    font.family: "Inter"
    font.pixelSize: 15
    font.weight: Font.DemiBold
    spacing: 9
    padding: 0
    opacity: enabled ? 1 : .42
    focusPolicy: Qt.TabFocus
    Accessible.name: text || tip
    scale: down ? .975 : 1
    Behavior on scale {
        NumberAnimation {
            duration: 80
        }
    }
    background: Rectangle {
        color: b.down ? Qt.darker(b.hoveredBg, 1.08) : b.hovered ? b.hoveredBg : b.rest
        border.width: b.visualFocus ? 2 : b.outlined ? 1 : 0
        border.color: b.visualFocus ? "#ffe8da" : "#30ffffff"
        radius: b.roundness
        Behavior on color {
            ColorAnimation {
                duration: 105
            }
        }
    }
    contentItem: Item {
        implicitWidth: row.width
        implicitHeight: row.height
        Row {
            id: row
            anchors.centerIn: parent
            spacing: b.spacing
            Glyph {
                name: b.glyph
                visible: !!b.glyph
                size: b.symbolSize
                color: b.ink
                anchors.verticalCenter: parent.verticalCenter
            }
            Txt {
                text: b.text
                visible: !!b.text
                color: b.ink
                font: b.font
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }
    ToolTip.visible: hovered && !!tip && !down
    ToolTip.text: tip
    ToolTip.delay: 550
    ToolTip.timeout: 3200
}
