import QtQuick

Rectangle {
    id: pulse
    objectName: "playbackPulse"
    property bool playing: false

    width: Math.min(96, Math.max(70, parent.height * .105))
    height: width
    anchors.centerIn: parent
    radius: width / 2
    color: "#ac0b0b10"
    border.color: "#24ffffff"
    antialiasing: true
    enabled: false
    opacity: 0
    visible: opacity > 0
    layer.enabled: visible

    function flash(play) {
        playing = play;
        burst.restart();
    }

    function clear() {
        burst.stop();
        opacity = 0;
    }

    Glyph {
        anchors.centerIn: parent
        anchors.horizontalCenterOffset: pulse.playing ? pulse.width * .027 : 0
        size: Math.round(pulse.width * .49)
        name: pulse.playing ? "play-filled" : "pause-filled"
        color: "white"
    }

    ParallelAnimation {
        id: burst
        SequentialAnimation {
            NumberAnimation {
                target: pulse
                property: "opacity"
                from: 0
                to: 1
                duration: 75
                easing.type: Easing.OutQuad
            }
            PauseAnimation { duration: 175 }
            NumberAnimation {
                target: pulse
                property: "opacity"
                to: 0
                duration: 300
                easing.type: Easing.InQuad
            }
        }
        SequentialAnimation {
            NumberAnimation {
                target: pulse
                property: "scale"
                from: .78
                to: 1
                duration: 175
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                target: pulse
                property: "scale"
                to: 1.18
                duration: 375
                easing.type: Easing.InQuad
            }
        }
    }
}
