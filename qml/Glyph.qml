import QtQuick
import QtQuick.Controls.impl

Item {
    id: g
    property string name: ""
    property int size: 20
    property color color: "#f8f6fb"
    implicitWidth: size
    implicitHeight: size
    IconImage {
        anchors.fill: parent
        source: g.name.length ? assetDir + "icons/" + g.name + ".svg" : ""
        sourceSize: Qt.size(g.size * 2, g.size * 2)
        fillMode: Image.PreserveAspectFit
        color: g.color
        smooth: true
    }
}
