import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: sheet
    property int fps: 60
    property int upscale: 1440
    property string method: "auto"
    property string mode: "open"
    property bool remember: false
    property bool skip: false
    property bool display: false
    property var meta: mode === "open" ? player.selection : mode === "live" ? player.video : ({})
    readonly property bool setup: mode === "prefs"
    readonly property bool tight: height < 675
    readonly property bool compact: height < 600
    readonly property bool original: fps === 0 || (meta.fps || 0) >= fps - .01
    readonly property bool blend: method === "blend" || !player.hasFlow
    readonly property bool isFlow: !blend && (method === "flow" || !player.hasRife || (method === "auto" && (fps > 60 || (meta.width || 0) > 2400)))
    readonly property var methods: {
        const choices = [
            {
                t: qsTr("Auto"),
                v: "auto"
            },
            {
                t: qsTr("Blend"),
                v: "blend"
            }
        ];
        if (player.hasRife)
            choices.push({
                t: "RIFE",
                v: "rife"
            });
        if (player.hasFlow)
            choices.push({
                t: qsTr("Fast"),
                v: "flow"
            });
        return choices;
    }
    readonly property string info: {
        if (!fps)
            return qsTr("Keep the original frame rate.")
        if (original)
            return qsTr("The source already meets or exceeds this frame rate.")
        if (blend)
            return qsTr("Linear frame blending · FFmpeg")
        const backend = isFlow ? "NVIDIA Optical Flow" : "RIFE · TensorRT RTX"
        const hint = method === "auto" ? qsTr("  ·  automatic")
                     : isFlow ? qsTr("  ·  low GPU load") : qsTr("  ·  neural interpolation")
        return backend + hint
    }
    signal closed
    signal launch(var opts, bool save)
    signal reset
    signal makeClip
    signal saveVideo
    function present(kind, o) {
        mode = kind;
        fps = o.fps;
        upscale = o.scale;
        method = methods.some(m => m.v === o.engine) ? o.engine : "auto";
        remember = kind === "prefs" || (kind === "open" && !!player.defaults.saved);
        skip = !!player.defaults.skip;
        display = true;
        scroll.contentY = 0;
        sheet.forceActiveFocus();
    }
    function submit() {
        launch({
            fps: sheet.fps,
            scale: sheet.upscale,
            engine: sheet.method,
            skip: sheet.skip
        }, remember || setup);
    }
    function caption(s) {
        return (s.width || 0) + " × " + (s.height || 0) + "   ·   " + Number(Number(s.fps || 0).toFixed(3)) + " FPS" + (s.codec ? "   ·   " + s.codec : "");
    }
    visible: opacity > 0
    opacity: display ? 1 : 0
    enabled: display
    Behavior on opacity {
        NumberAnimation {
            duration: 120
        }
    }
    Rectangle {
        anchors.fill: parent
        color: "#aa06060c"
    }
    MouseArea {
        anchors.fill: parent
        onClicked: sheet.closed()
    }
    Rectangle {
        id: card
        anchors.centerIn: parent
        color: "#1b1b25"
        border.color: "#38ffffff"
        radius: 24
        width: Math.min(488, parent.width - 36)
        height: Math.min(sheet.height - 30, body.implicitHeight + head.height + foot.height + 12)
        scale: sheet.display ? 1 : .985
        Behavior on scale {
            NumberAnimation {
                duration: 145
                easing.type: Easing.OutCubic
            }
        }
        MouseArea {
            anchors.fill: parent
        }
        Item {
            id: head
            x: 26
            width: parent.width - 48
            height: sheet.compact ? 50 : sheet.tight ? 58 : 73
            Txt {
                anchors.verticalCenter: parent.verticalCenter
                text: sheet.setup ? qsTr("Settings") : sheet.mode === "open" ? qsTr("Before you watch") : qsTr("Playback settings")
                font.pixelSize: 23
                font.weight: Font.Bold
                font.letterSpacing: -.65
            }
            Btn {
                objectName: "closeProfile"
                glyph: "x"
                tip: qsTr("Close  ·  Esc")
                width: 34
                height: 34
                roundness: 17
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                onClicked: sheet.closed()
            }
        }
        Flickable {
            id: scroll
            anchors.top: head.bottom
            anchors.bottom: foot.top
            width: parent.width
            clip: true
            contentHeight: body.implicitHeight + 6
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.VerticalFlick
            ScrollBar.vertical: ScrollBar {
                policy: scroll.contentHeight > scroll.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
            }
            Column {
                id: body
                x: 26
                width: parent.width - 52
                spacing: sheet.compact ? 7 : sheet.tight ? 12 : 20
                Rectangle {
                    visible: !sheet.setup
                    width: parent.width
                    height: sheet.compact ? 48 : sheet.tight ? 66 : 76
                    color: "#292934"
                    radius: 14
                    Rectangle {
                        id: pic
                        x: 10
                        anchors.verticalCenter: parent.verticalCenter
                        height: parent.height - 20
                        width: height * 16 / 9
                        radius: 8
                        color: "#181821"
                        clip: true
                        Glyph {
                            anchors.centerIn: parent
                            name: "film"
                            size: 22
                            color: "#9997ad"
                        }
                        Image {
                            anchors.fill: parent
                            source: sheet.meta.thumb || ""
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            cache: false
                            smooth: true
                            visible: status === Image.Ready
                        }
                    }
                    Column {
                        anchors.left: pic.right
                        anchors.leftMargin: 14
                        anchors.right: parent.right
                        anchors.rightMargin: 12
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 5
                        Txt {
                            text: sheet.meta.name || ""
                            elide: Text.ElideMiddle
                            width: parent.width
                            font.pixelSize: 15
                            font.weight: Font.DemiBold
                        }
                        Txt {
                            text: sheet.caption(sheet.meta)
                            width: parent.width
                            elide: Text.ElideRight
                            font.pixelSize: 12
                            color: "#b4b1c2"
                        }
                    }
                }
                Column {
                    spacing: sheet.compact ? 4 : 8
                    width: parent.width
                    Txt {
                        text: qsTr("Frame rate")
                        font.weight: Font.DemiBold
                    }
                    Segment {
                        height: sheet.compact ? 40 : 44
                        objectName: "fps"
                        width: parent.width
                        choices: [
                            {
                                t: qsTr("Source"),
                                v: 0
                            },
                            {
                                t: "48 FPS",
                                v: 48
                            },
                            {
                                t: "60 FPS",
                                v: 60
                            },
                            {
                                t: "120 FPS",
                                v: 120
                            }
                        ]
                        current: sheet.fps
                        onPick: v => sheet.fps = v
                    }
                }
                Column {
                    spacing: sheet.compact ? 4 : 8
                    width: parent.width
                    Row {
                        spacing: 8
                        Txt {
                            text: qsTr("Upscaling")
                            font.weight: Font.DemiBold
                        }
                        Txt {
                            text: player.software ? qsTr("CPU playback · available on export") : "Anime4K"
                            color: "#a8a6b9"
                            font.pixelSize: 14
                        }
                    }
                    Segment {
                        height: sheet.compact ? 40 : 44
                        objectName: "scale"
                        enabled: !player.software
                        opacity: enabled ? 1 : .45
                        width: parent.width
                        choices: [
                            {
                                t: qsTr("Off"),
                                v: 0
                            },
                            {
                                t: "1440p",
                                v: 1440
                            },
                            {
                                t: "4K",
                                v: 2160
                            }
                        ]
                        current: sheet.upscale
                        onPick: v => sheet.upscale = v
                    }
                }
                Column {
                    spacing: sheet.compact ? 4 : 8
                    width: parent.width
                    Txt {
                        text: qsTr("Interpolation")
                        font.weight: Font.DemiBold
                    }
                    Segment {
                        height: sheet.compact ? 40 : 44
                        objectName: "engine"
                        width: parent.width
                        enabled: !sheet.original
                        opacity: enabled ? 1 : .46
                        choices: sheet.methods
                        current: sheet.method
                        onPick: v => sheet.method = v
                    }
                    Txt {
                        visible: !sheet.compact
                        text: sheet.info
                        width: parent.width
                        font.pixelSize: 13
                        color: "#afadbf"
                        wrapMode: Text.WordWrap
                    }
                }
                Rectangle {
                    height: 1
                    width: parent.width
                    color: "#27ffffff"
                }
                Column {
                    width: parent.width
                    spacing: 2
                    Tick {
                        objectName: "remember"
                        width: parent.width
                        visible: !sheet.setup
                        height: sheet.compact ? 26 : 32
                        text: qsTr("Remember these settings")
                        checked: sheet.remember
                        onClicked: sheet.remember = checked
                    }
                    Tick {
                        objectName: "skip"
                        width: parent.width
                        visible: sheet.remember || sheet.setup
                        height: sheet.compact ? 26 : 32
                        text: qsTr("Start playback immediately")
                        checked: sheet.skip
                        onClicked: sheet.skip = checked
                    }
                    Txt {
                        visible: sheet.setup
                        width: parent.width
                        wrapMode: Text.WordWrap
                        font.pixelSize: 13
                        color: "#aeacbd"
                        text: sheet.skip ? qsTr("Opening a file will start playback immediately using this profile.") : qsTr("These options will be selected when you open a video.")
                    }
                }
            }
        }
        RowLayout {
            id: foot
            height: sheet.compact ? 62 : sheet.tight ? 74 : 88
            x: 26
            width: parent.width - 52
            anchors.bottom: parent.bottom
            spacing: 10
            Btn {
                objectName: "secondary"
                visible: sheet.mode !== "open"
                text: sheet.setup ? qsTr("Reset") : qsTr("Cancel")
                font.pixelSize: 14
                onClicked: {
                    if (sheet.setup) {
                        sheet.reset();
                    } else {
                        sheet.closed();
                    }
                }
                outlined: true
                height: 46
                Layout.preferredHeight: 46
                Layout.preferredWidth: 116
            }
            Btn {
                objectName: "makeClip"
                visible: sheet.mode === "open"
                enabled: (sheet.meta.duration || 0) > 0
                glyph: "scissors"
                symbolSize: 17
                text: qsTr("Clip")
                outlined: true
                font.pixelSize: 14
                Layout.preferredHeight: 46
                Layout.preferredWidth: 124
                onClicked: sheet.makeClip()
            }
            Btn {
                objectName: "exportFromProfile"
                visible: sheet.mode === "open"
                glyph: "download"
                symbolSize: 17
                text: qsTr("Export")
                outlined: true
                font.pixelSize: 14
                Layout.preferredHeight: 46
                Layout.preferredWidth: 124
                onClicked: sheet.saveVideo()
            }
            Btn {
                objectName: "confirm"
                glyph: sheet.mode === "open" ? "play" : "check"
                text: sheet.setup ? qsTr("Save") : sheet.mode === "open" ? qsTr("Play") : qsTr("Apply")
                Layout.fillWidth: true
                Layout.preferredHeight: 46
                primary: true
                onClicked: sheet.submit()
            }
        }
    }
}
