import QtQuick
import QtQuick.Controls

Item {
    id: home
    property bool unobstructed: true
    signal choose
    signal keysHelp
    signal showSaved
    signal preferences
    readonly property real side: Math.round(width * .068)
    readonly property bool small: width < 935 || height < 610
    Image {
        anchors.fill: parent
        source: assetDir + "coast.svg"
        sourceSize: Qt.size(1920, 1080)
        fillMode: Image.PreserveAspectCrop
        horizontalAlignment: Image.AlignHCenter
        verticalAlignment: Image.AlignVCenter
        smooth: true
        mipmap: true
    }
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop {
                position: 0
                color: "#66070611"
            }
            GradientStop {
                position: .32
                color: "#58070611"
            }
            GradientStop {
                position: .63
                color: "#00070611"
            }
        }
    }
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop {
                position: 0
                color: "#49060812"
            }
            GradientStop {
                position: .21
                color: "#00060812"
            }
            GradientStop {
                position: .69
                color: "#00060812"
            }
            GradientStop {
                position: 1
                color: "#93060812"
            }
        }
    }
    Row {
        x: Math.round(widthOffset)
        y: home.small ? 21 : 30
        spacing: 10
        property int widthOffset: home.small ? 24 : 35
        Image {
            source: assetDir + "aki.svg"
            height: 42
            width: 42
            sourceSize: Qt.size(88, 88)
            anchors.verticalCenter: parent.verticalCenter
        }
        Txt {
            text: "Aki Player"
            font.pixelSize: 23
            font.weight: Font.Bold
            font.letterSpacing: -.75
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    Btn {
        objectName: "language"
        anchors.right: saved.left
        anchors.rightMargin: 10
        y: gear.y
        width: 48
        height: 40
        soft: true
        outlined: true
        text: player.language === "ru" ? "EN" : "RU"
        font.pixelSize: 13
        tip: player.language === "ru" ? "English" : "Русский"
        onClicked: player.toggleLanguage()
    }
    Btn {
        id: saved
        objectName: "savedVideos"
        anchors.right: keys.left
        anchors.rightMargin: 10
        y: gear.y
        height: 40
        glyph: "list-video"
        symbolSize: 18
        soft: true
        outlined: true
        text: qsTr("Saved videos")
        font.pixelSize: 14
        onClicked: home.showSaved()
    }
    Btn {
        id: keys
        anchors.right: gear.left
        anchors.rightMargin: 10
        y: gear.y
        width: 40
        height: 40
        glyph: "keyboard"
        soft: true
        outlined: true
        tip: qsTr("Keyboard shortcuts  ·  Ctrl+/")
        onClicked: home.keysHelp()
    }
    Btn {
        id: gear
        objectName: "homeSettings"
        anchors.right: parent.right
        anchors.rightMargin: home.small ? 25 : 36
        y: home.small ? 21 : 30
        text: qsTr("Settings")
        glyph: "settings"
        soft: true
        outlined: true
        symbolSize: 17
        font.pixelSize: 14
        height: 40
        onClicked: home.preferences()
    }
    Column {
        opacity: home.unobstructed ? 1 : 0
        Behavior on opacity {
            NumberAnimation {
                duration: 120
            }
        }
        x: home.side
        y: Math.round((home.height - height) * .475)
        spacing: home.small ? 13 : 18
        Txt {
            text: qsTr("What’s on?")
            font.pixelSize: Math.min(home.small ? 43 : 58, Math.round(home.width * .053))
            font.weight: Font.Bold
            font.letterSpacing: -1.9
        }
        Txt {
            text: qsTr("Drop a video here or choose a file\nfrom your computer.")
            font.pixelSize: home.small ? 16 : 18
            font.weight: Font.Normal
            color: "#e0dfe8"
            lineHeight: 1.26
        }
        Item {
            height: home.small ? 0 : 3
            width: 1
        }
        Row {
            spacing: 17
            Btn {
                id: chooseButton
                objectName: "choose"
                text: qsTr("Open video file")
                glyph: "folder-open"
                primary: true
                symbolSize: 21
                spacing: 11
                font.pixelSize: 16
                font.weight: Font.Bold
                height: 54
                width: 204
                roundness: 15
                onClicked: home.choose()
            }
            Row {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 5
                Repeater {
                    model: ["Ctrl", "O"]
                    delegate: Rectangle {
                        required property string modelData
                        implicitHeight: 25
                        implicitWidth: cap.implicitWidth + 14
                        radius: 6
                        color: "#401c1b27"
                        border.color: "#43ffffff"
                        Txt {
                            id: cap
                            text: parent.modelData
                            font.pixelSize: 12
                            color: "#dedee8"
                            font.weight: Font.Medium
                            anchors.centerIn: parent
                        }
                    }
                }
            }
        }
    }
    Row {
        opacity: home.unobstructed ? (hovered.hovered ? 1 : .87) : 0
        Behavior on opacity {
            NumberAnimation {
                duration: 120
            }
        }
        x: home.side
        anchors.bottom: parent.bottom
        anchors.bottomMargin: home.small ? 27 : 40
        spacing: 16
        Repeater {
            model: [
                {
                    ic: "activity",
                    n: player.defaults.fps ? player.defaults.fps + " FPS" : qsTr("Source frame rate")
                },
                {
                    ic: "image-up",
                    n: player.defaults.scale ? "Anime4K  ·  " + (player.defaults.scale === 2160 ? "4K" : "1440p") : qsTr("No upscaling")
                }
            ]
            delegate: Row {
                required property var modelData
                required property int index
                spacing: 9
                Rectangle {
                    height: 16
                    anchors.verticalCenter: parent.verticalCenter
                    width: 1
                    color: "#60ffffff"
                    visible: index === 1
                }
                Item {
                    width: 0
                    height: 1
                    visible: index === 1
                }
                Glyph {
                    name: modelData.ic
                    color: "#ff9071"
                    size: 18
                    anchors.verticalCenter: parent.verticalCenter
                }
                Txt {
                    text: modelData.n
                    font.pixelSize: 14
                    color: "#e0dfeb"
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
        Glyph {
            name: "chevron-right"
            size: 16
            color: "#b9b8cb"
            anchors.verticalCenter: parent.verticalCenter
        }
        HoverHandler {
            id: hovered
            cursorShape: Qt.PointingHandCursor
        }
        TapHandler {
            onTapped: home.preferences()
        }
    }
}
