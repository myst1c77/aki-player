import QtQuick
import QtQuick.Controls
import QtQuick.Window
import QtQuick.Dialogs
import Aki 1.0

ApplicationWindow {
    id: win
    objectName: "aki"
    width: Math.max(minimumWidth, Math.min(1140, Screen.desktopAvailableWidth * .86))
    height: Math.min(728, Screen.desktopAvailableHeight * .86)
    minimumHeight: 510
    minimumWidth: 760
    visible: true
    color: "#07070b"
    title: player.active ? (player.video.name || "") + " — Aki Player" : "Aki Player"
    property bool held: false
    property bool wasMax: false
    property bool dragging: false
    property bool inFull: visibility === Window.FullScreen
    property bool busy: player.probing || player.loading
    property bool showHelp: false
    property bool skipOnce: false
    property string toastText: ""
    readonly property bool dialog: profile.display || openDialog.visible || subDialog.visible || showHelp
    readonly property bool canControl: player.active && player.ready && !dialog && !busy
    function hold() {
        if (player.active && !player.paused) {
            held = true;
            player.pause(true);
        }
    }
    function release() {
        if (held && player.active)
            player.pause(false);
        held = false;
    }
    function pick(manual) {
        if (busy || dialog)
            return;
        hold();
        watch.panel = "";
        skipOnce = manual;
        openDialog.currentFolder = player.userFolder();
        openDialog.open();
    }
    function drop(url) {
        if (!url)
            return;
        const file = url.toString().toLowerCase();
        if (/\.(ass|srt|vtt|ssa|sub|sup)$/.test(file)) {
            player.subtitle(url);
            return;
        }
        if (!!profile.display) {
            player.discard();
            profile.display = false;
        }
        hold();
        watch.panel = "";
        player.open(url);
    }
    function settings() {
        if (busy || dialog)
            return;
        watch.panel = "";
        hold();
        profile.present(player.active ? "live" : "prefs", player.active ? player.applied : player.defaults);
    }
    function fullScreen() {
        if (inFull) {
            if (wasMax)
                showMaximized();
            else
                showNormal();
        } else {
            wasMax = visibility === Window.Maximized;
            showFullScreen();
        }
        watch.wake();
    }
    function goHome() {
        if (inFull)
            fullScreen();
        player.discard();
        held = false;
        watch.panel = "";
        player.stop();
    }
    function toast(s) {
        toastText = s;
        toastTimer.restart();
    }
    function closeProfile() {
        profile.display = false;
        player.discard();
        release();
        watch.wake();
    }
    function cancel() {
        if (showHelp) {
            showHelp = false;
            release();
        } else if (profile.display)
            closeProfile();
        else if (watch.panel)
            watch.panel = "";
        else if (player.probing) {
            player.discard();
            release();
        } else if (inFull)
            fullScreen();
        else if (player.active)
            goHome();
    }
    function quick(op) {
        if (!canControl)
            return;
        let p = player.applied;
        let f = p.fps || player.defaults.fps || 60;
        let s = p.scale || player.defaults.scale || 1440;
        if (op === 1 || op === 2)
            f = 0;
        if (op === 1 || op === 3)
            s = 0;
        if (op === 5) {
            f = p.fps === 48 ? 60 : p.fps === 60 ? 120 : 48;
            s = p.scale;
        }
        player.start({
            fps: f,
            scale: s,
            engine: p.engine,
            skip: p.skip
        }, true, player.paused);
        watch.wake();
    }
    function help() {
        if (dialog || busy)
            return;
        hold();
        showHelp = true;
    }
    FileDialog {
        id: openDialog
        objectName: "videoPicker"
        title: qsTr("Open video")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Videos (*.mkv *.mp4 *.avi *.webm *.mov *.m4v *.ts *.m2ts *.mpg *.mpeg *.flv *.ogv *.wmv *.vob *.mxf *.MKV *.MP4 *.AVI *.MOV *.WEBM)"), qsTr("All files (*)")]
        onAccepted: player.open(selectedFile)
        onRejected: {
            win.skipOnce = false;
            win.release();
        }
    }
    FileDialog {
        id: subDialog
        title: qsTr("Open subtitles")
        nameFilters: [qsTr("Subtitles (*.ass *.srt *.vtt *.ssa *.sub *.sup)"), qsTr("All files (*)")]
        onAccepted: {
            player.subtitle(selectedFile);
            win.release();
        }
        onRejected: win.release()
    }
    Connections {
        target: player
        function onSelected() {
            let direct = player.defaults.skip && !win.skipOnce;
            win.skipOnce = false;
            if (direct) {
                win.held = false;
                player.start(player.defaults, false, false);
            } else
                profile.present("open", player.defaults);
        }
        function onOops(msg) {
            win.toast(msg);
            win.skipOnce = false;
            win.release();
        }
        function onNotice(msg) {
            win.toast(msg);
        }
        function onFirstFrame() {
            watch.wake();
        }
    }
    VideoSurface {
        id: viewport
        objectName: "viewport"
        anchors.centerIn: parent
        videoRatio: player.video.ratio || 16 / 9
        targetHeight: player.active ? (player.applied.actualScale || 0) : 0
        width: player.active ? Math.max(4, Math.min(parent.width, parent.height * videoRatio)) : 8
        height: player.active ? Math.max(4, width / videoRatio) : 8
    }
    Home {
        anchors.fill: parent
        visible: !player.active
        objectName: "home"
        unobstructed: !win.dialog && !player.probing
        onKeysHelp: win.help()
        onChoose: win.pick(false)
        onPreferences: win.settings()
    }
    Watch {
        id: watch
        objectName: "watch"
        anchors.fill: parent
        visible: player.active && player.ready
        locked: win.dialog
        full: win.inFull
        onBack: win.goHome()
        onChange: win.pick(false)
        onPreferences: win.settings()
        onExpand: win.fullScreen()
        onSubtitles: {
            win.hold();
            subDialog.currentFolder = player.userFolder();
            subDialog.open();
        }
        onFeedback: msg => win.toast(msg)
    }
    Rectangle {
        anchors.fill: parent
        color: player.probing ? "#ae06060c" : "#0e0e15"
        visible: win.busy
        MouseArea {
            anchors.fill: parent
        }
        Column {
            anchors.centerIn: parent
            spacing: 16
            Glyph {
                id: spinner
                anchors.horizontalCenter: parent.horizontalCenter
                name: "loader-circle"
                size: 38
                color: "#ff8366"
                RotationAnimator on rotation {
                    from: 0
                    to: 360
                    duration: 1100
                    loops: Animation.Infinite
                    running: win.busy
                }
            }
            Txt {
                text: player.probing ? qsTr("Opening file…") : player.method === "rife" ? qsTr("Starting RIFE…") : qsTr("Opening video…")
                font.pixelSize: 20
                font.weight: Font.DemiBold
                anchors.horizontalCenter: parent.horizontalCenter
            }
            Txt {
                text: player.probing ? player.selection.name || "" : player.video.name || ""
                width: Math.min(510, win.width * .7)
                elide: Text.ElideMiddle
                color: "#a9a8b8"
                horizontalAlignment: Text.AlignHCenter
            }
            Btn {
                text: qsTr("Cancel")
                onClicked: win.cancel()
                anchors.horizontalCenter: parent.horizontalCenter
            }
        }
    }
    Profile {
        id: profile
        objectName: "profile"
        anchors.fill: parent
        onClosed: win.closeProfile()
        onReset: {
            player.clearDefaults();
            present("prefs", player.defaults);
            win.toast(qsTr("Default settings restored"));
        }
        onLaunch: (opts, save) => {
            if (save)
                player.persist(opts);
            profile.display = false;
            if (profile.mode === "prefs") {
                win.release();
                win.toast(qsTr("Settings saved"));
                return;
            }
            const live = profile.mode === "live";
            const keepPaused = live && !win.held && player.paused;
            win.held = false;
            if (live && opts.fps === player.applied.fps && opts.scale === player.applied.scale && opts.engine === player.applied.engine) {
                if (!keepPaused)
                    player.pause(false);
            } else
                player.start(opts, live, keepPaused);
        }
    }
    Rectangle {
        visible: win.showHelp
        anchors.fill: parent
        color: "#b005040b"
        MouseArea {
            anchors.fill: parent
            onClicked: win.cancel()
        }
        Rectangle {
            width: 454
            height: content.implicitHeight + 48
            radius: 20
            anchors.centerIn: parent
            color: "#20212a"
            border.color: "#30ffffff"
            Column {
                id: content
                width: parent.width - 48
                spacing: 9
                anchors.centerIn: parent
                Item {
                    height: 36
                    width: parent.width
                    Txt {
                        text: qsTr("Keyboard shortcuts")
                        font.pixelSize: 22
                        font.weight: Font.Bold
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Btn {
                        glyph: "x"
                        width: 32
                        height: 32
                        anchors.right: parent.right
                        onClicked: win.cancel()
                    }
                }
                Repeater {
                    model: [[qsTr("Open file"), "Ctrl + O"], [qsTr("Show options before playback"), "Ctrl + Shift + O"], [qsTr("Settings"), "S"], [qsTr("Play or pause"), qsTr("Space")], [qsTr("Seek 5 seconds"), "←   →"], [qsTr("Volume and mute"), "↑   ↓   M"], [qsTr("Full screen"), "F"], [qsTr("Audio and subtitles"), "A   V"], [qsTr("Playback stats"), "I"], [qsTr("Original and upscale only"), "F1   F2"], [qsTr("FPS only and both enhancements"), "F3   F4"], [qsTr("Cycle frame rate"), "F5"], [qsTr("Back"), "Esc"]]
                    delegate: Item {
                        required property var modelData
                        width: content.width
                        height: 20
                        Txt {
                            text: parent.modelData[0]
                            font.pixelSize: 14
                        }
                        Txt {
                            text: parent.modelData[1]
                            color: "#ff987e"
                            font.pixelSize: 14
                            anchors.right: parent.right
                        }
                    }
                }
            }
        }
    }
    DropArea {
        id: dropZone
        objectName: "dropZone"
        anchors.fill: parent
        enabled: !openDialog.visible && !subDialog.visible && !win.showHelp && !player.loading
        onEntered: drag => {
            if (!drag.hasUrls) {
                drag.accepted = false;
                return;
            }
            win.dragging = true;
            if (drag.supportedActions & Qt.CopyAction)
                drag.accept(Qt.CopyAction);
            else if (drag.supportedActions & Qt.LinkAction)
                drag.accept(Qt.LinkAction);
            else
                drag.accepted = true;
        }
        onExited: win.dragging = false
        onDropped: drop => {
            win.dragging = false;
            if (drop.hasUrls && drop.urls.length) {
                // The file manager must never be told to remove a source file.
                if (drop.supportedActions & Qt.CopyAction)
                    drop.accept(Qt.CopyAction);
                else if (drop.supportedActions & Qt.LinkAction)
                    drop.accept(Qt.LinkAction);
                else
                    drop.accepted = false;
                const files = drop.urls.filter(u => player.localFile(u));
                win.skipOnce = player.manualDrop();
                win.drop(files[0] || drop.urls[0]);
                if (files.length > 1)
                    win.toast(qsTr("Opening the first file"));
            }
        }
        Rectangle {
            visible: win.dragging
            anchors.fill: parent
            anchors.margins: 14
            border.color: "#ff8d72"
            border.width: 2
            color: "#ee15131d"
            radius: 22
            Column {
                anchors.centerIn: parent
                spacing: 16
                Glyph {
                    anchors.horizontalCenter: parent.horizontalCenter
                    name: "upload"
                    size: 48
                    color: "#ff896c"
                }
                Txt {
                    text: qsTr("Drop your video here")
                    font.pixelSize: 24
                    font.weight: Font.DemiBold
                }
            }
        }
    }
    Timer {
        id: toastTimer
        interval: 4000
        onTriggered: win.toastText = ""
    }
    Rectangle {
        visible: !!win.toastText
        color: "#fa292933"
        radius: 14
        border.color: "#39ffffff"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: win.canControl ? 120 : 26
        width: Math.min(win.width - 60, toastMsg.implicitWidth + 40)
        height: toastMsg.implicitHeight + 24
        Txt {
            id: toastMsg
            anchors.centerIn: parent
            width: Math.min(implicitWidth, win.width - 100)
            text: win.toastText
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }
        MouseArea {
            anchors.fill: parent
            onClicked: win.toastText = ""
        }
    }
    Shortcut {
        sequence: "Ctrl+O"
        onActivated: win.pick(false)
    }
    Shortcut {
        sequence: "Ctrl+Shift+O"
        onActivated: win.pick(true)
    }
    Shortcut {
        sequence: "S"
        onActivated: win.settings()
    }
    Shortcut {
        sequence: "Ctrl+,"
        onActivated: win.settings()
    }
    Shortcut {
        sequence: "Esc"
        enabled: !openDialog.visible && !subDialog.visible
        onActivated: win.cancel()
    }
    Shortcut {
        sequence: "?"
        onActivated: win.help()
    }
    Shortcut {
        sequence: "Ctrl+/"
        onActivated: win.help()
    }
    Shortcut {
        sequence: "Return"
        enabled: profile.display
        onActivated: profile.submit()
    }
    Shortcut {
        sequence: "Enter"
        enabled: profile.display
        onActivated: profile.submit()
    }
    Shortcut {
        sequence: "Space"
        enabled: win.canControl
        onActivated: watch.togglePlayback()
    }
    Shortcut {
        sequence: "F"
        enabled: win.canControl
        onActivated: win.fullScreen()
    }
    Shortcut {
        sequence: "F11"
        enabled: win.canControl
        onActivated: win.fullScreen()
    }
    Shortcut {
        sequence: "I"
        enabled: win.canControl
        onActivated: watch.showStats = !watch.showStats
    }
    Shortcut {
        sequence: "A"
        enabled: win.canControl
        onActivated: watch.togglePanel("audio")
    }
    Shortcut {
        sequence: "V"
        enabled: win.canControl
        onActivated: watch.togglePanel("sub")
    }
    Shortcut {
        sequence: "M"
        enabled: win.canControl
        onActivated: player.toggleMute()
    }
    Shortcut {
        sequence: "Left"
        enabled: win.canControl
        onActivated: watch.skip(-5)
    }
    Shortcut {
        sequence: "Right"
        enabled: win.canControl
        onActivated: watch.skip(5)
    }
    Shortcut {
        sequence: "Up"
        enabled: win.canControl
        onActivated: {
            player.changeVolume(player.volume + 5);
            watch.wake();
        }
    }
    Shortcut {
        sequence: "Down"
        enabled: win.canControl
        onActivated: {
            player.changeVolume(player.volume - 5);
            watch.wake();
        }
    }
    Shortcut {
        sequence: "F1"
        enabled: win.canControl
        onActivated: win.quick(1)
    }
    Shortcut {
        sequence: "F2"
        enabled: win.canControl
        onActivated: win.quick(2)
    }
    Shortcut {
        sequence: "F3"
        enabled: win.canControl
        onActivated: win.quick(3)
    }
    Shortcut {
        sequence: "F4"
        enabled: win.canControl
        onActivated: win.quick(4)
    }
    Shortcut {
        sequence: "F5"
        enabled: win.canControl
        onActivated: win.quick(5)
    }
}
