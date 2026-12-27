import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Time.js" as Time

Item {
    id: watch
    property bool full: false
    property bool showStats: false
    property bool locked: false
    property bool awake: true
    property string panel: ""
    property alias selectionBar: clipBar
    signal exportRequested(bool selection)
    readonly property bool inUse: clipBar.editing || player.ended || locked || !!panel || timeline.pressed || level.pressed

    readonly property bool controls: inUse || awake
    readonly property var pref: player.applied
    signal back
    signal change
    signal preferences
    signal subtitles
    signal expand
    signal feedback(string msg)
    function time(s) {
        s = Math.max(0, Math.floor(s || 0));
        const h = Math.floor(s / 3600), m = Math.floor((s % 3600) / 60), t = s % 60;
        return (h ? h + ":" : "") + (m < 10 ? "0" : "") + m + ":" + (t < 10 ? "0" : "") + t;
    }
    function togglePlayback() {
        if (locked || !player.active || !player.ready)
            return;
        pulse.flash(player.paused || player.ended);
        player.toggle();
        wake();
    }
    function wake() {
        awake = true;
        fade.restart();
    }
    function togglePanel(kind) {
        panel = panel === kind ? "" : kind;
        wake();
    }
    function skip(seconds) {
        player.seek(player.position + seconds);
        wake();
    }
    function trackName(t) {
        let s = t.title || t.lang || (qsTr("Track ") + t.id);
        return s + ((t.lang && t.title) ? "  ·  " + String(t.lang).toUpperCase() : "");
    }
    function trackItems() {
        if (panel === "chapters")
            return player.chapters.map((x, i) => ({
                        id: i,
                        title: time(x.time) + "   " + (x.title || (qsTr("Chapter ") + (i + 1))),
                        time: x.time
                    }));
        const a = player.tracks.filter(t => t.type === panel);
        return panel === "sub" ? [
            {
                id: -1,
                title: qsTr("Subtitles off")
            }
        ].concat(a) : a;
    }
    Timer {
        id: fade
        interval: 2500
        onTriggered: if (!watch.inUse)
            watch.awake = false
    }
    readonly property bool playbackPaused: player.paused
    onPlaybackPausedChanged: if (visible)
        wake()
    onVisibleChanged: {
        if (visible)
            wake();
        else {
            pulse.clear();
            fade.stop();
            single.stop();
            panel = "";
        }
    }
    onInUseChanged: {
        if (inUse)
            fade.stop();
        else if (visible)
            wake();
    }
    PlaybackPulse {
        id: pulse
    }
    HoverHandler {
        id: pointer
        property point previous: Qt.point(-1, -1)
        onPointChanged: {
            // Hover changes caused by fading an item are not mouse movement.
            const p = point.position;
            if (previous.x !== p.x || previous.y !== p.y) {
                previous = p;
                watch.wake();
            }
        }
        cursorShape: watch.controls ? Qt.ArrowCursor : Qt.BlankCursor
    }
    Timer {
        id: single
        interval: 225
        onTriggered: watch.togglePlayback()
    }
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: watch.controls ? Qt.ArrowCursor : Qt.BlankCursor
        onClicked: m => {
            watch.wake();
            if (watch.panel) {
                watch.panel = "";
                return;
            }
            if (m.button === Qt.RightButton) {
                watch.preferences();
                return;
            }
            single.restart();
        }
        onDoubleClicked: m => {
            single.stop();
            watch.expand();
        }
        onWheel: wheel => {
            player.changeVolume(player.volume + (wheel.angleDelta.y > 0 ? 4 : -4));
            watch.wake();
        }
    }
    Rectangle {
        width: parent.width
        height: 110
        gradient: Gradient {
            GradientStop {
                position: 0
                color: "#ba020207"
            }
            GradientStop {
                position: 1
                color: "#00020207"
            }
        }
        opacity: top.opacity
    }
    RowLayout {
        id: top
        anchors.top: parent.top
        anchors.topMargin: 17
        anchors.left: parent.left
        anchors.leftMargin: 19
        anchors.right: parent.right
        anchors.rightMargin: 19
        spacing: 10
        opacity: watch.controls ? 1 : 0
        visible: opacity > 0
        enabled: watch.controls
        Behavior on opacity {
            NumberAnimation {
                duration: 160
            }
        }
        Btn {
            objectName: "homeBack"
            glyph: "arrow-left"
            tip: qsTr("Home")
            onClicked: watch.back()
        }
        Txt {
            text: player.video.name || ""
            Layout.fillWidth: true
            elide: Text.ElideMiddle
            font.weight: Font.DemiBold
            font.pixelSize: 16
        }
        Btn {
            objectName: "status"
            soft: true
            tip: qsTr("Playback stats  ·  I")
            roundness: 11
            symbolSize: 16
            glyph: "activity"
            font.pixelSize: 13
            height: 36
            implicitHeight: 36
            text: (pref.actualFps ? pref.actualFps + " FPS" : (Number((player.video.fps || 0).toFixed(2)) + " FPS")) + (pref.actualScale ? "   ·   " + (pref.actualScale === 2160 ? "4K" : "1440p") : "")
            onClicked: watch.showStats = !watch.showStats
        }
        Btn {
            objectName: "trim"
            glyph: "scissors"
            soft: true
            chosen: clipBar.editing
            tip: qsTr("Select a clip  ·  C")
            text: watch.width >= 950 ? qsTr("Clip") : ""
            font.pixelSize: 13
            implicitHeight: 36
            enabled: player.length > 0
            onClicked: {
                clipBar.editing = !clipBar.editing;
                clipBar.preview = false;
                watch.panel = "";
            }
        }
        Btn {
            objectName: "saveVideo"
            glyph: "download"
            soft: true
            tip: qsTr("Export video  ·  Ctrl+E")
            text: watch.width >= 850 ? qsTr("Export") : ""
            font.pixelSize: 13
            implicitHeight: 36
            onClicked: watch.exportRequested(clipBar.editing && clipBar.marked)
        }
        Btn {
            objectName: "pickVideo"
            glyph: "folder-open"
            tip: qsTr("Open another video  ·  Ctrl+O")
            onClicked: watch.change()
        }
        Btn {
            objectName: "liveSettings"
            glyph: "settings"
            tip: qsTr("Settings  ·  S")
            onClicked: watch.preferences()
        }
    }
    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 155
        opacity: bottom.opacity
        gradient: Gradient {
            GradientStop {
                position: 0
                color: "#00010105"
            }
            GradientStop {
                position: 1
                color: "#e4010106"
            }
        }
    }
    Column {
        id: bottom
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 15
        x: 25
        width: parent.width - 50
        spacing: 4
        opacity: watch.controls ? 1 : 0
        visible: opacity > 0
        enabled: watch.controls
        Behavior on opacity {
            NumberAnimation {
                duration: 160
            }
        }
        ClipBar {
            id: clipBar
            width: parent.width
            onSaveClip: watch.exportRequested(true)
            onFeedback: message => watch.feedback(message)
        }
        Slider {
            id: timeline
            objectName: "seek"
            width: parent.width
            height: 30
            hoverEnabled: true
            enabled: player.ready && player.length > 0
            from: 0
            to: Math.max(.001, player.length)
            leftPadding: 0
            rightPadding: 0
            live: false
            // Keep the thumb under the pointer until the chosen time is published.
            property bool dragging: false
            Binding on value {
                when: !timeline.dragging
                value: player.position
                restoreMode: Binding.RestoreNone
            }
            onPressedChanged: {
                if (pressed) {
                    dragging = true;
                } else if (dragging) {
                    if (enabled)
                        player.seek(value);
                    dragging = false;
                }
            }
            onMoved: watch.wake()
            background: Rectangle {
                x: timeline.leftPadding
                width: timeline.availableWidth
                y: (timeline.height - height) / 2
                height: timeline.hovered || timeline.pressed ? 6 : 4
                radius: height / 2
                color: "#60ffffff"
                Rectangle {
                    height: parent.height
                    radius: parent.radius
                    color: "#ff8166"
                    width: parent.width * timeline.visualPosition
                }
                Rectangle {
                    visible: clipBar.editing && clipBar.marked
                    x: parent.width * clipBar.start / timeline.to
                    width: Math.max(2, parent.width * (clipBar.until - clipBar.start) / timeline.to)
                    height: 10
                    anchors.verticalCenter: parent.verticalCenter
                    radius: 3
                    color: "#e6ffc493"
                    Rectangle { width: 3; height: 18; y: -4; radius: 1; color: "#fff4ed" }
                    Rectangle { anchors.right: parent.right; width: 3; height: 18; y: -4; radius: 1; color: "#fff4ed" }
                }
                Repeater {
                    model: player.chapters
                    delegate: Rectangle {
                        required property var modelData
                        x: parent.width * (modelData.time || 0) / timeline.to
                        height: parent.height
                        width: 2
                        color: "#a0000000"
                    }
                }
            }
            handle: Rectangle {
                width: 14
                height: 14
                radius: 7
                x: (timeline.availableWidth - width) * timeline.visualPosition
                y: (timeline.height - height) / 2
                color: "#fff7ef"
                visible: timeline.hovered || timeline.pressed || timeline.visualFocus
            }
            HoverHandler {
                id: seekHover
                cursorShape: Qt.PointingHandCursor
            }
            Rectangle {
                visible: timeline.hovered || timeline.pressed
                color: "#e01a1721"
                radius: 8
                width: previewTime.width + 20
                height: 30
                x: Math.max(0, Math.min(parent.width - width, seekHover.point.position.x - width / 2))
                y: clipBar.editing ? -86 : -30
                Txt {
                    id: previewTime
                    anchors.centerIn: parent
                    font.pixelSize: 13
                    text: watch.time(timeline.to * (timeline.pressed ? timeline.visualPosition : seekHover.point.position.x / Math.max(1, timeline.width)))
                }
            }
        }
        RowLayout {
            width: parent.width
            spacing: 6
            Btn {
                objectName: "playPause"
                glyph: player.ended ? "refresh-cw" : player.paused ? "play" : "pause"
                tip: qsTr("Play or pause  ·  Space")
                symbolSize: 25
                onClicked: watch.togglePlayback()
            }
            Btn {
                glyph: "undo-2"
                tip: qsTr("Back 5 s  ·  ←")
                onClicked: watch.skip(-5)
            }
            Btn {
                glyph: "redo-2"
                tip: qsTr("Forward 5 s  ·  →")
                onClicked: watch.skip(5)
            }
            Txt {
                leftPadding: 7
                text: Time.stamp(timeline.pressed ? timeline.visualPosition * timeline.to : player.position, clipBar.editing) + "  /  " + watch.time(player.length)
                font.pixelSize: 14
            }
            Item {
                Layout.fillWidth: true
            }
            Btn {
                objectName: "mute"
                glyph: player.muted || player.volume < 1 ? "volume-x" : player.volume < 44 ? "volume-1" : "volume-2"
                tip: qsTr("Mute or unmute  ·  M")
                onClicked: player.toggleMute()
            }
            Slider {
                id: level
                objectName: "volume"
                from: 0
                to: 100
                stepSize: 1
                value: player.muted ? 0 : player.volume
                Layout.preferredWidth: watch.width < 860 ? 65 : 92
                Layout.rightMargin: 12
                hoverEnabled: true
                onMoved: player.changeVolume(value)
                background: Rectangle {
                    x: level.leftPadding
                    y: (level.height - 4) / 2
                    width: level.availableWidth
                    height: 4
                    radius: 2
                    color: "#60ffffff"
                    Rectangle {
                        height: 4
                        width: parent.width * level.visualPosition
                        color: "white"
                        radius: 2
                    }
                }
                handle: Rectangle {
                    x: level.leftPadding + (level.availableWidth - width) * level.visualPosition
                    y: (level.height - height) / 2
                    width: 11
                    height: 11
                    radius: 6
                    color: "white"
                }
                HoverHandler {
                    cursorShape: Qt.PointingHandCursor
                }
                ToolTip.visible: hovered || pressed
                ToolTip.text: Math.round(value) + "%"
            }
            Btn {
                visible: player.chapters.length > 0 && (watch.width > 790 || !clipBar.editing)
                glyph: "list-video"
                tip: qsTr("Chapters")
                onClicked: watch.togglePanel("chapters")
            }
            Btn {
                objectName: "audio"
                glyph: "audio-lines"
                tip: qsTr("Audio tracks  ·  A")
                onClicked: watch.togglePanel("audio")
            }
            Btn {
                objectName: "subs"
                glyph: "captions"
                tip: qsTr("Subtitles  ·  V")
                onClicked: watch.togglePanel("sub")
            }
            Btn {
                objectName: "fs"
                glyph: watch.full ? "minimize" : "maximize"
                tip: qsTr("Full screen  ·  F")
                onClicked: watch.expand()
            }
        }
    }
    Rectangle {
        visible: watch.showStats
        x: 28
        y: 82
        width: summary.implicitWidth + 34
        height: summary.implicitHeight + 26
        color: "#de14141c"
        radius: 13
        Txt {
            id: summary
            anchors.centerIn: parent
            lineHeight: 1.42
            font.pixelSize: 14
            text: {
                const size = (player.video.width || 0) + " × " + (player.video.height || 0)
                const source = Number((player.video.fps || 0).toFixed(3)) + " FPS"
                const scale = pref.actualScale ? "Anime4K " + (pref.actualScale === 2160 ? "4K" : "1440p") : qsTr("No upscaling")
                const modes = { blend: qsTr("Blend"), rife: "RIFE · TensorRT RTX", flow: "NVIDIA Optical Flow" }
                const motion = modes[player.method] || qsTr("Source frame rate")
                const rate = Number(player.stats.rate || 0).toFixed(1)
                const counters = player.method === "rife" || player.method === "flow"
                const generated = counters ? qsTr("\nGenerated per second: ") + (player.stats.generated || 0) + "     " : "\n"
                return size + "   /   " + source + "\n" + scale + "   /   " + motion
                       + qsTr("\nOutput: ") + rate + qsTr(" FPS     Dropped: ") + (player.stats.drops || 0)
                       + generated + "A/V: " + (player.stats.sync || 0) + qsTr(" ms")
            }
        }
    }
    Btn {
        anchors.centerIn: parent
        visible: player.ended && !watch.locked
        text: qsTr("Play again")
        primary: true
        glyph: "rotate-ccw"
        width: 210
        height: 52
        onClicked: watch.togglePlayback()
    }
    Rectangle {
        id: menu
        visible: !!watch.panel
        anchors.right: parent.right
        anchors.rightMargin: 26
        anchors.bottom: bottom.top
        anchors.bottomMargin: 8
        width: 344
        height: Math.min(watch.height - 160, Math.max(105, options.implicitHeight + 28))
        radius: 18
        color: "#fa1c1c25"
        border.color: "#30ffffff"
        MouseArea {
            anchors.fill: parent
        }
        Flickable {
            anchors.fill: parent
            anchors.margins: 14
            clip: true
            contentHeight: options.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            Column {
                id: options
                spacing: 4
                width: parent.width
                RowLayout {
                    width: parent.width
                    height: 38
                    Txt {
                        text: watch.panel === "audio" ? qsTr("Audio tracks") : watch.panel === "sub" ? qsTr("Subtitles") : qsTr("Chapters")
                        font.pixelSize: 17
                        font.weight: Font.Bold
                        leftPadding: 10
                        Layout.fillWidth: true
                    }
                    Btn {
                        glyph: "x"
                        implicitWidth: 32
                        implicitHeight: 32
                        onClicked: watch.panel = ""
                    }
                }
                Repeater {
                    model: watch.panel ? watch.trackItems() : []
                    delegate: Btn {
                        required property var modelData
                        objectName: watch.panel + "-" + modelData.id
                        width: parent.width
                        height: 40
                        chosen: watch.panel === "audio" ? player.audioId === modelData.id : watch.panel === "sub" && player.subId === modelData.id
                        tip: watch.trackName(modelData)
                        contentItem: RowLayout {
                            spacing: 8
                            Glyph {
                                Layout.leftMargin: 8
                                name: "check"
                                visible: parent.parent.chosen
                                color: "#ff9378"
                                size: 17
                            }
                            Txt {
                                Layout.leftMargin: parent.parent.chosen ? 0 : 10
                                Layout.rightMargin: 6
                                Layout.fillWidth: true
                                text: watch.trackName(parent.parent.modelData)
                                elide: Text.ElideRight
                                font.pixelSize: 14
                            }
                        }
                        onClicked: {
                            if (watch.panel === "chapters")
                                player.seek(modelData.time);
                            else
                                player.track(watch.panel, modelData.id);
                            watch.panel = "";
                        }
                    }
                }
                Txt {
                    visible: watch.panel === "audio" && !watch.trackItems().length
                    leftPadding: 10
                    text: qsTr("No audio tracks")
                    color: "#a7a5b5"
                    font.pixelSize: 14
                }
                Btn {
                    visible: watch.panel === "sub"
                    glyph: "plus"
                    symbolSize: 17
                    text: qsTr("Load subtitle file")
                    font.pixelSize: 14
                    width: parent.width
                    outlined: true
                    onClicked: {
                        watch.panel = "";
                        watch.subtitles();
                    }
                }
            }
        }
    }
}
