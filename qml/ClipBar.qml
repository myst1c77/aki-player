import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Time.js" as Time

Rectangle {
    id: bar
    objectName: "clipBar"
    property bool editing: false
    property real start: 0
    property real end: -1
    property bool preview: false
    property bool seekingStart: false
    readonly property real until: end < 0 ? player.length : Math.min(end, player.length)
    readonly property bool marked: start > 0 || end >= 0
    readonly property bool typing: beginText.activeFocus || endText.activeFocus
    signal saveClip
    signal feedback(string message)
    height: 54
    visible: editing
    color: "#ec191922"
    radius: 13
    border.color: "#31ffffff"

    function reset() {
        preview = false;
        start = 0;
        end = -1;
    }
    function positionAt(at) {
        preview = false;
        player.seek(at);
        player.pause(true);
    }
    function setMark(first, time) {
        if (player.length <= 0)
            return;
        editing = true;
        preview = false;
        if (time < 0 || time > player.length + .001) {
            feedback(qsTr("Enter a time within the video, for example 01:12.500."));
            return;
        }
        const t = Math.min(player.length, time);
        if (first) {
            if (t >= player.length)
                return;
            if (t >= until)
                end = -1;
            start = t;
        } else if (t <= start) {
            feedback(qsTr("Move forward before setting the end."));
        } else {
            end = t;
        }
    }
    function playSelection() {
        if (preview) {
            preview = false;
            player.pause(true);
            return;
        }
        seekingStart = true;
        preview = true;
        player.seek(start);
        player.pause(false);
    }
    Connections {
        target: player
        function onNewVideo() {
            bar.reset();
            bar.editing = false;
        }
        function onProgress() {
            if (!bar.preview || !player.active || player.loading)
                return;
            if (bar.seekingStart && Math.abs(player.position - bar.start) < .15)
                bar.seekingStart = false;
            if (!bar.seekingStart && player.position >= bar.until - .001) {
                bar.preview = false;
                player.pause(true);
            }
        }
        function onStateChanged() {
            if (player.ended || !player.active || (player.paused && !bar.seekingStart))
                bar.preview = false;
        }
    }
    component TimeInput: TextField {
        required property bool first
        property real value: first ? bar.start : bar.until
        Layout.preferredWidth: bar.width >= 845 ? 111 : 96
        Layout.preferredHeight: 34
        color: "#fff8f2"
        selectionColor: "#96523f"
        font.family: "Inter"
        font.pixelSize: bar.width >= 845 ? 13 : 12
        horizontalAlignment: TextInput.AlignHCenter
        selectByMouse: true
        leftPadding: 2
        rightPadding: 2
        inputMethodHints: Qt.ImhFormattedNumbersOnly
        maximumLength: 15
        Accessible.name: first ? qsTr("Clip start") : qsTr("Clip end")
        background: Rectangle {
            radius: 7
            color: "#101016"
            border.color: parent.activeFocus ? "#ff8c70" : "#20ffffff"
        }
        Component.onCompleted: text = Time.stamp(value, true)
        onValueChanged: if (!activeFocus) text = Time.stamp(value, true)
        onEditingFinished: {
            if (text !== Time.stamp(value, true))
                bar.setMark(first, Time.parse(text));
            text = Time.stamp(value, true);
        }
        onAccepted: bar.forceActiveFocus()
        Keys.onEscapePressed: {
            text = Time.stamp(value, true);
            bar.forceActiveFocus();
        }
        ToolTip.visible: hovered && !activeFocus
        ToolTip.delay: 450
        ToolTip.text: first ? qsTr("Edit start time") : qsTr("Edit end time")
    }
    component SmallButton: Btn {
        Layout.preferredHeight: 34
        Layout.preferredWidth: bar.width >= 845 ? 36 : 30
        roundness: 8
        symbolSize: 17
    }
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        spacing: bar.width >= 845 ? 6 : 3
        SmallButton {
            objectName: "previousFrame"
            glyph: "step-back"
            tip: qsTr("Previous frame  ·  ,")
            onClicked: player.frameStep(-1)
        }
        SmallButton {
            objectName: "nextFrame"
            glyph: "step-forward"
            tip: qsTr("Next frame  ·  .")
            onClicked: player.frameStep(1)
        }
        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 18; color: "#37ffffff" }
        SmallButton {
            objectName: "markIn"
            glyph: "mark-a"
            tip: qsTr("Set start here  ·  [")
            chosen: true
            onClicked: bar.setMark(true, player.position)
        }
        TimeInput { id: beginText; first: true; objectName: "inTime" }
        Txt { text: "–"; color: "#aeaebf" }
        TimeInput { id: endText; first: false; objectName: "outTime" }
        SmallButton {
            objectName: "markOut"
            glyph: "mark-b"
            tip: qsTr("Set end here  ·  ]")
            chosen: true
            onClicked: bar.setMark(false, player.position)
        }
        SmallButton {
            glyph: "rotate-ccw"
            tip: qsTr("Reset the selection")
            enabled: bar.marked
            onClicked: bar.reset()
        }
        Item { Layout.fillWidth: true }
        Txt {
            visible: bar.width > 835
            text: Time.stamp(bar.until - bar.start, true)
            font.pixelSize: 13
            color: "#ffab94"
        }
        SmallButton {
            objectName: "previewSelection"
            glyph: bar.preview ? "pause" : "play"
            tip: qsTr("Preview selection")
            onClicked: bar.playSelection()
        }
        Btn {
            objectName: "saveClip"
            glyph: "download"
            symbolSize: 16
            text: qsTr("Save clip")
            primary: true
            font.pixelSize: 13
            enabled: bar.until > bar.start
            Layout.preferredHeight: 36
            roundness: 9
            onClicked: bar.saveClip()
        }
        SmallButton {
            glyph: "x"
            tip: qsTr("Hide clip controls")
            onClicked: {
                bar.preview = false;
                bar.editing = false;
            }
        }
    }
}
