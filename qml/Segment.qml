import QtQuick

Rectangle {
    id: bar
    required property var choices
    required property var current
    signal pick(var choice)
    color: "#101017"
    border.color: "#1cffffff"
    height: 44
    radius: 12
    Row {
        x: 4
        y: 4
        width: parent.width - 8
        height: parent.height - 8
        spacing: 3
        Repeater {
            model: bar.choices
            delegate: Btn {
                required property var modelData
                required property int index
                objectName: bar.objectName + "-" + modelData.v
                width: (parent.width - (bar.choices.length - 1) * parent.spacing) / bar.choices.length
                height: parent.height
                text: modelData.t
                roundness: 9
                chosen: bar.current === modelData.v
                rest: chosen ? "#49302f" : "transparent"
                hoveredBg: chosen ? "#553834" : "#2a2a34"
                ink: chosen ? "#ff997e" : "#c3c1cd"
                font.pixelSize: width < 82 ? 13 : 14
                font.weight: chosen ? Font.Bold : Font.Medium
                Accessible.checkable: true
                Accessible.checked: chosen
                onClicked: bar.pick(modelData.v)
            }
        }
    }
}
