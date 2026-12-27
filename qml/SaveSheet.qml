import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import "Time.js" as Time

Item {
    id: sheet
    objectName: "saveSheet"
    property string page: ""
    property var meta: ({})
    property bool useClip: false
    property bool hasClip: false
    property real begin: 0
    property real finish: 0
    property int resolution: 0
    property int fps: 0
    property string format: "mp4"
    property string look: "film"
    property bool cpu: false
    property int audioIndex: -1
    property url customPath
    property bool quitting: false
    property bool clearRequested: false
    readonly property bool picking: saveDialog.visible
    readonly property bool configuring: page === "configure"
    readonly property bool history: page === "history"
    readonly property bool status: page === "status"
    readonly property bool done: exporter.phase === "done"
    readonly property bool tight: height < 635
    readonly property bool compact: height < 582
    readonly property var options: ({
        clip: useClip, fromSec: begin, toSec: finish, scale: resolution, fps: fps,
        format: format, look: look, audio: audioIndex, cpu: cpu
    })
    readonly property var result: configuring ? exporter.describe(meta, options) : ({})
    readonly property url destination: !configuring ? "" :
        (customPath.toString().length ? customPath : exporter.suggested(meta, options))
    readonly property var tracks: {
        const choices = (meta.audio || []).map((a, i) => ({
            value: a.index,
            title: (i+1) + "  ·  " + (a.name || (a.lang && a.lang !== "und" ? String(a.lang).toUpperCase() : qsTr("Track"))) +
                   (a.codec ? "  ·  " + a.codec : "")
        }));
        choices.push({value: -1, title: qsTr("No audio")});
        return choices;
    }
    signal closeRequested
    signal playSaved(url file)
    signal started
    signal feedback(string text)
    signal quitAfterCancel
    visible: !!page
    enabled: visible

    function present(source, profile, selection, start, end, selectedAudio) {
        meta = source;
        begin = start;
        finish = end;
        hasClip = selection;
        useClip = selection;
        format = "mp4";
        look = "film";
        const target = profile.scale || 0;
        resolution = target && Math.max(source.width, source.height) < target * 16 / 9 &&
                    Math.min(source.width, source.height) < target ? target : 0;
        fps = profile.fps || 0;
        cpu = false;
        customPath = "";
        const choices = source.audio || [];
        const selected = choices.find(a => a.index === selectedAudio) ||
                         choices.find(a => a.lang === "rus" || a.lang === "ru") ||
                         choices.find(a => a.preferred) || choices[0];
        audioIndex = selected ? selected.index : -1;
        page = "configure";
        body.contentY = 0;
        forceActiveFocus();
    }
    function showJob(exitRequest) {
        quitting = !!exitRequest;
        page = "status";
        forceActiveFocus();
    }
    function showHistory() {
        clearRequested = false;
        exporter.refresh();
        page = "history";
        files.positionViewAtBeginning();
        forceActiveFocus();
    }
    function start() {
        const output = destination;
        if (!configuring || !output.toString().length || exporter.busy)
            return;
        const startedOk = exporter.start(meta, options, output);
        if (startedOk)
            started();
        showJob(false);
    }
    function reveal(file) {
        if (!exporter.reveal(file))
            feedback(qsTr("The file is unavailable. It may have been moved."));
    }
    function choosePath() {
        saveDialog.selectedFile = destination;
        saveDialog.open();
    }
    function summary() {
        const r = result;
        if (r.error)
            return r.error;
        return r.width + " × " + r.height +
                (r.fps ? "   ·   " + Number(r.fps.toFixed(3)) + " FPS" : "") +
                (r.duration ? "   ·   " + Time.stamp(r.duration, useClip) : "") +
                (r.hdr ? "   ·   HDR → SDR" : "");
    }

    FileDialog {
        id: saveDialog
        objectName: "outputPicker"
        fileMode: FileDialog.SaveFile
        options: FileDialog.DontConfirmOverwrite
        title: qsTr("Save a new copy")
        nameFilters: [sheet.format.toUpperCase() + " (*." + sheet.format + ")"]
        defaultSuffix: sheet.format
        onAccepted: sheet.customPath = selectedFile
    }
    MouseArea {
        anchors.fill: parent
        onClicked: sheet.closeRequested()
        onWheel: wheel => wheel.accepted = true
    }
    Rectangle {
        anchors.fill: parent
        color: "#b006060c"
    }
    Rectangle {
        id: card
        anchors.centerIn: parent
        width: Math.min(sheet.width - 38, sheet.configuring ? 712 : sheet.history ? 646 : 544)
        height: Math.min(sheet.height - 26, head.height + foot.height +
            (sheet.configuring ? fields.implicitHeight + 10 : sheet.history ?
                Math.min(380, Math.max(164, files.count * 68 + 12)) : report.implicitHeight + 24))
        radius: 22
        color: "#1b1b25"
        border.color: "#38ffffff"
        MouseArea {
            anchors.fill: parent
        }
        RowLayout {
            id: head
            x: 25
            width: parent.width - 50
            height: sheet.tight ? 59 : 76
            spacing: 13
            Rectangle {
                implicitWidth: 40
                implicitHeight: 40
                radius: 13
                color: sheet.status && sheet.done ? "#183a33" : "#40282b"
                Glyph {
                    anchors.centerIn: parent
                    size: 21
                    color: sheet.status && sheet.done ? "#73e3b5" : "#ff9679"
                    name: sheet.history ? "list-video" : sheet.status && sheet.done ? "check" :
                          sheet.configuring && sheet.useClip ? "scissors" : "download"
                }
            }
            Column {
                Layout.fillWidth: true
                spacing: 2
                Txt {
                    text: sheet.history ? qsTr("Saved videos") :
                          sheet.configuring ? (sheet.useClip ? qsTr("Export clip") : qsTr("Export video")) :
                          sheet.quitting && exporter.busy ? qsTr("Stop the export and exit?") :
                          sheet.done ? qsTr("Video saved") : exporter.busy ? qsTr("Saving video") :
                          exporter.phase === "cancelled" ? qsTr("Export cancelled") : qsTr("Export failed")
                    font.pixelSize: 21
                    font.weight: Font.Bold
                    font.letterSpacing: -.5
                }
                Txt {
                    visible: sheet.configuring
                    text: sheet.meta.name || ""
                    width: parent.width
                    color: "#bab7ca"
                    font.pixelSize: 12
                    elide: Text.ElideMiddle
                }
            }
            Btn {
                objectName: "closeSave"
                glyph: "x"
                tip: qsTr("Close  ·  Esc")
                implicitWidth: 34
                implicitHeight: 34
                onClicked: sheet.closeRequested()
            }
        }
        Flickable {
            id: body
            anchors.top: head.bottom
            anchors.bottom: foot.top
            width: parent.width
            clip: true
            visible: sheet.configuring
            contentHeight: fields.implicitHeight + 8
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {
                policy: body.contentHeight > body.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
            }

            Column {
                id: fields
                x: 25
                width: parent.width - 50
                spacing: sheet.tight ? 7 : 15
                Rectangle {
                    width: parent.width
                    height: sheet.tight ? 46 : 54
                    radius: 12
                    color: "#292934"
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 14
                        anchors.rightMargin: 9
                        spacing: 8
                        Glyph { name: "film"; size: 18; color: "#ff9c82" }
                        Txt {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            color: sheet.result.error ? "#ffac96" : "#ffffff"
                            text: sheet.configuring ? sheet.summary() : ""
                        }
                        Segment {
                            objectName: "exportPart"
                            visible: sheet.hasClip
                            Layout.preferredHeight: 36
                            Layout.preferredWidth: 226
                            choices: [{t: qsTr("Full video"), v: false}, {t: qsTr("Selection"), v: true}]
                            current: sheet.useClip
                            onPick: v => {
                                sheet.useClip = v;
                                if (v && sheet.format === "mkv")
                                    sheet.format = "mp4";
                                sheet.customPath = "";
                            }
                        }
                    }
                }
                component OptionGroup: Column {
                    property string title
                    width: (fields.width - 22) / 2
                    spacing: 6
                    Txt {
                        text: parent.title
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                    }
                }
                component Hint: Txt {
                    width: parent.width
                    font.pixelSize: 12
                    lineHeight: 1.15
                    color: "#b8b6c8"
                    wrapMode: Text.WordWrap
                    height: Math.max(34, implicitHeight)
                }
                Row {
                    width: parent.width
                    spacing: 22
                    Column {
                        width: (fields.width - 22) / 2
                        spacing: sheet.tight ? 8 : 16
                        OptionGroup {
                            title: qsTr("Picture")
                            Segment {
                                objectName: "exportLook"
                                width: parent.width
                                height: 40
                                choices: [{t: qsTr("Film"), v: "film"}, {t: "Anime4K", v: "anime"},
                                          {t: qsTr("Neutral"), v: "none"}]
                                current: sheet.look
                                onPick: v => sheet.look = v
                            }
                            Hint {
                                text: sheet.look === "film" ? qsTr("Light noise reduction and sharpening for live action.") :
                                      sheet.look === "none" ? qsTr("Resize only, without denoising or sharpening.") :
                                      sheet.cpu ? qsTr("CPU mode uses Lanczos and edge sharpening.") :
                                      qsTr("Anime4K for animation. Uses Vulkan when available.")
                            }
                        }
                        OptionGroup {
                            title: qsTr("Resolution")
                            Segment {
                                objectName: "exportScale"
                                width: parent.width
                                height: 40
                                choices: [{t: qsTr("Source"), v: 0}, {t:"1080p", v:1080}, {t:"1440p", v:1440}, {t:"4K", v:2160}]
                                current: sheet.resolution
                                onPick: v => sheet.resolution = v
                            }
                        }
                        OptionGroup {
                            title: qsTr("Frame rate")
                            Segment {
                                objectName: "exportFps"
                                width: parent.width
                                height: 40
                                choices: [{t: qsTr("Native"), v: 0}, {t:"48",v:48},{t:"60",v:60},{t:"120",v:120}]
                                current: sheet.fps
                                onPick: v => sheet.fps = v
                            }
                            Hint {
                                visible: !sheet.compact
                                text: sheet.result.interpolate ? qsTr("Blends frames for smoother motion. Fast movement may show double edges.") :
                                                               qsTr("Keeps the original frame rate.")
                            }
                        }
                    }
                    Column {
                        width: (fields.width - 22) / 2
                        spacing: sheet.tight ? 8 : 16
                        OptionGroup {
                            title: qsTr("File format")
                            Segment {
                                objectName: "exportFormat"
                                width: parent.width
                                height: 40
                                choices: {
                                    const list = [{t: "MP4", v:"mp4"}, {t:"MOV",v:"mov"}];
                                    if (!sheet.useClip)
                                        list.push({t:"MKV",v:"mkv"});
                                    return list;
                                }
                                current: sheet.format
                                onPick: v => {
                                    sheet.format = v;
                                    sheet.customPath = "";
                                }
                            }
                            Hint {
                                text: sheet.format === "mp4" ? qsTr("H.264 + AAC. For playback, sharing and editing.") :
                                      sheet.format === "mov" ? qsTr("ProRes 422 + PCM for editing. Very large files.") :
                                      qsTr("H.264 with all original audio tracks and embedded subtitles.")
                            }
                        }
                        OptionGroup {
                            title: qsTr("Audio")
                            ComboBox {
                                id: audioChoice
                                objectName: "exportAudio"
                                width: parent.width
                                height: 40
                                enabled: sheet.format !== "mkv" && sheet.tracks.length > 1
                                model: sheet.tracks
                                textRole: "title"
                                valueRole: "value"
                                currentIndex: sheet.tracks.findIndex(a => a.value === sheet.audioIndex)
                                onActivated: i => sheet.audioIndex = sheet.tracks[i].value
                                background: Rectangle {
                                    radius: 11
                                    color: "#101017"
                                    border.color: audioChoice.visualFocus ? "#ff987b" : "#22ffffff"
                                }
                                contentItem: Txt {
                                    text: sheet.format === "mkv" ? qsTr("All audio tracks") : audioChoice.currentText
                                    color: audioChoice.enabled ? "#f7f6fb" : "#bcbaca"
                                    elide: Text.ElideRight
                                    leftPadding: 8
                                    rightPadding: 24
                                    font.pixelSize: 13
                                }
                                indicator: Glyph {
                                    x: audioChoice.width - 29
                                    y: (audioChoice.height - height) / 2
                                    name: "chevron-right"
                                    rotation: 90
                                    size: 16
                                    visible: audioChoice.enabled
                                }
                                popup: Popup {
                                    y: audioChoice.height + 4
                                    width: audioChoice.width
                                    implicitHeight: Math.min(contentItem.implicitHeight + 12, 186)
                                    padding: 6
                                    background: Rectangle {
                                        color: "#282833"
                                        border.color: "#44ffffff"
                                        radius: 11
                                    }
                                    contentItem: ListView {
                                        clip: true
                                        implicitHeight: contentHeight
                                        model: audioChoice.popup.visible ? audioChoice.delegateModel : null
                                        currentIndex: audioChoice.highlightedIndex
                                        ScrollBar.vertical: ScrollBar {}
                                    }
                                }
                                delegate: ItemDelegate {
                                    required property var modelData
                                    required property int index
                                    width: audioChoice.width - 12
                                    height: 36
                                    hoverEnabled: true
                                    background: Rectangle {
                                        color: parent.hovered || parent.index === audioChoice.currentIndex ? "#4c3538" : "transparent"
                                        radius: 7
                                    }
                                    contentItem: Txt {
                                        text: parent.modelData.title
                                        font.pixelSize: 13
                                        elide: Text.ElideRight
                                    }
                                }
                            }
                        }
                        OptionGroup {
                            title: qsTr("Acceleration")
                            Segment {
                                objectName: "exportDevice"
                                width: parent.width
                                height: 40
                                choices: [{t: qsTr("Auto"), v:false},{t: qsTr("CPU only"),v:true}]
                                current: sheet.cpu
                                onPick: v => sheet.cpu = v
                            }
                            Hint {
                                visible: !sheet.compact
                                text: sheet.cpu ? qsTr("Works without a graphics card. May take longer.") :
                                      sheet.format === "mov" ? qsTr("ProRes is encoded on the CPU.") :
                                      qsTr("Tries NVIDIA, Intel and AMD, then falls back to the CPU.")
                            }
                        }
                    }
                }
                Rectangle { width: parent.width; height: 1; color: "#20ffffff" }
                RowLayout {
                    width: parent.width
                    spacing: 12
                    Column {
                        Layout.fillWidth: true
                        spacing: 4
                        Txt {
                            text: qsTr("Save to")
                            font.pixelSize: 13
                            color: "#b9b6c9"
                        }
                        Txt {
                            width: parent.width
                            text: exporter.displayPath(sheet.destination)
                            font.pixelSize: 13
                            elide: Text.ElideMiddle
                            ToolTip.visible: pathHover.hovered
                            ToolTip.text: text
                            ToolTip.delay: 450
                            HoverHandler { id: pathHover }
                        }
                    }
                    Btn {
                        objectName: "chooseDestination"
                        text: qsTr("Change…")
                        glyph: "folder-open"
                        symbolSize: 16
                        font.pixelSize: 13
                        outlined: true
                        implicitHeight: 38
                        onClicked: sheet.choosePath()
                    }
                }
            }
        }
        ListView {
            id: files
            anchors.top: head.bottom
            anchors.bottom: foot.top
            x: 20
            width: parent.width - 40
            visible: sheet.history
            model: sheet.history ? exporter.recent : []
            clip: true
            spacing: 6
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                required property var modelData
                required property int index
                width: files.width - 8
                height: 62
                radius: 12
                color: "#292934"
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 10
                    Btn {
                        objectName: "recentPlay-" + index
                        glyph: "play"
                        chosen: true
                        tip: qsTr("Play")
                        onClicked: sheet.playSaved(modelData.url)
                    }
                    Column {
                        Layout.fillWidth: true
                        spacing: 4
                        Txt { text: modelData.name; width: parent.width; elide: Text.ElideMiddle; font.pixelSize: 14 }
                        Txt { text: modelData.size + "   ·   " + modelData.path; width: parent.width; elide: Text.ElideMiddle; font.pixelSize: 12; color: "#aaaabb" }
                    }
                    Btn {
                        glyph: "folder-open"
                        tip: qsTr("Show in folder")
                        onClicked: sheet.reveal(modelData.url)
                    }
                }
            }
            Txt {
                anchors.centerIn: parent
                visible: files.count === 0
                width: parent.width - 40
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                lineHeight: 1.4
                color: "#c5c1d0"
                text: qsTr("Your exported videos will appear here.\nOpen a video and choose Export or Clip.")
            }
        }
        Column {
            id: report
            x: 25
            width: parent.width - 50
            visible: sheet.status
            anchors.top: head.bottom
            anchors.topMargin: 10
            spacing: 14
            Txt {
                width: parent.width
                text: sheet.quitting && exporter.busy ? qsTr("The unfinished copy will be discarded. The source will be kept.") :
                      exporter.phase === "prepare" ? qsTr("Checking hardware acceleration…") :
                      exporter.phase === "verify" ? qsTr("Checking the saved video…") :
                      exporter.phase === "render" ? exporter.engine :
                      sheet.done ? exporter.fileSize + "   ·   " + exporter.engine :
                      exporter.phase === "failed" ? exporter.failure : qsTr("The source video is unchanged.")
                wrapMode: Text.WordWrap
                font.pixelSize: 15
            }
            Rectangle {
                width: parent.width
                height: 7
                visible: exporter.busy && !sheet.quitting
                radius: 4
                color: "#3d3c4a"
                Rectangle {
                    width: parent.width * exporter.progress
                    height: parent.height
                    radius: 4
                    color: "#ff8c70"
                    Behavior on width { NumberAnimation { duration: 180 } }
                }
            }
            RowLayout {
                visible: exporter.busy && !sheet.quitting
                width: parent.width
                Txt { text: Math.floor(exporter.progress * 100) + "%"; color: "#ff997e"; font.weight: Font.Bold }
                Item { Layout.fillWidth: true }
                Txt {
                    color: "#b8b6c8"
                    font.pixelSize: 13
                    text: (exporter.speed > 0 ? exporter.speed.toFixed(2) + "×   " : "") +
                          (exporter.remaining >= 0 ? qsTr("About %1 left").arg(Time.stamp(Math.ceil(exporter.remaining), false)) : "")
                }
            }
            Txt {
                visible: text.length > 0 && !sheet.quitting
                text: exporter.note
                wrapMode: Text.WordWrap
                color: "#ffb69e"
                font.pixelSize: 13
                width: parent.width
            }
            Txt {
                visible: sheet.done || exporter.busy
                text: exporter.displayPath(exporter.file)
                wrapMode: Text.WrapAnywhere
                maximumLineCount: 3
                elide: Text.ElideMiddle
                font.pixelSize: 13
                color: "#c3c0d0"
                width: parent.width
            }
            Txt {
                visible: exporter.phase === "failed" && text.length > 0
                text: exporter.details
                font.pixelSize: 12
                width: parent.width
                wrapMode: Text.WrapAnywhere
                maximumLineCount: 5
                elide: Text.ElideRight
                color: "#b8b6c8"
            }
        }
        RowLayout {
            id: foot
            x: 25
            width: parent.width - 50
            anchors.bottom: parent.bottom
            height: sheet.tight ? 60 : 78
            spacing: 10
            Txt {
                visible: sheet.configuring || sheet.history
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                font.pixelSize: 12
                color: "#b5b3c5"
                text: sheet.history ? (sheet.clearRequested ? qsTr("Remove these entries? The videos stay on disk.") :
                                      qsTr("Up to 20 recent exports on this computer.")) :
                                      qsTr("Creates a separate file. Your original stays intact.")
            }
            Btn {
                visible: sheet.history && files.count > 0
                text: sheet.clearRequested ? qsTr("Clear list") : qsTr("Clear history…")
                font.pixelSize: 13
                onClicked: {
                    if (sheet.clearRequested)
                        exporter.forgetHistory();
                    sheet.clearRequested = !sheet.clearRequested;
                }
            }
            Btn {
                visible: sheet.configuring || sheet.history
                text: sheet.history ? qsTr("Close") : qsTr("Back")
                outlined: true
                onClicked: sheet.closeRequested()
            }
            Btn {
                visible: sheet.configuring
                objectName: "exportStart"
                enabled: !sheet.result.error && !exporter.busy && sheet.destination.toString().length > 0
                text: sheet.useClip ? qsTr("Save clip") : qsTr("Save video")
                glyph: "download"
                primary: true
                onClicked: sheet.start()
            }
            Btn {
                visible: sheet.status && exporter.busy
                objectName: "cancelJob"
                text: sheet.quitting ? qsTr("Stop and exit") : qsTr("Cancel export")
                outlined: true
                onClicked: {
                    if (sheet.quitting)
                        sheet.quitAfterCancel();
                    exporter.cancel();
                }
            }
            Btn {
                visible: sheet.status && !exporter.busy && !sheet.done
                text: qsTr("Change options")
                outlined: true
                onClicked: {
                    sheet.customPath = "";
                    sheet.page = "configure";
                }
            }
            Btn {
                visible: sheet.status && sheet.done
                objectName: "showOutput"
                glyph: "folder-open"
                text: qsTr("Show in folder")
                outlined: true
                onClicked: sheet.reveal(exporter.file)
            }
            Item { visible: sheet.status; Layout.fillWidth: true }
            Btn {
                visible: sheet.status
                objectName: "jobPrimary"
                primary: true
                text: sheet.done ? qsTr("Play") : exporter.busy ?
                      (sheet.quitting ? qsTr("Keep working") : qsTr("Run in background")) : qsTr("Close")
                glyph: sheet.done ? "play" : ""
                onClicked: sheet.done ? sheet.playSaved(exporter.file) : sheet.closeRequested()
            }
        }
    }
}
