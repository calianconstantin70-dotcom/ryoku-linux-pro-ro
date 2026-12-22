import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import Lithic
import Ryoku.Ui.Singletons
import shell.services as Ryoku
import shell.barkit as Style

PanelWindow {
    id: root
    required property var modelData
    screen: modelData
    color: "transparent"
    implicitHeight: 46
    anchors { top: true; left: true; right: true }
    margins { top: 6; left: 10; right: 10 }
    WlrLayershell.namespace: "noctalia-nomarchy-bar"

    readonly property string ownerId: "nn-bar-" + Qt.application.arguments.length + "-" + Math.random().toString(36).substring(2, 10)
    readonly property bool isRo: (Quickshell.env("LANG") || Qt.locale().name || "").toLowerCase().indexOf("ro") === 0

    property string gamingCmd: ""
    property string aiCmd: ""
    property bool controlOpen: false
    property string mediaTitle: ""
    property string clockText: ""
    property int activeWs: 1

    readonly property bool hasGamingTool: root.gamingCmd !== ""
    readonly property bool hasAiTool: root.aiCmd !== ""

    function tr(ro, en) { return root.isRo ? ro : en; }
    function updateClock() {
        var d = new Date();
        var hh = String(d.getHours()).padStart(2, "0");
        var mm = String(d.getMinutes()).padStart(2, "0");
        var daysRo = ["Dum", "Lun", "Mar", "Mie", "Joi", "Vin", "Sâm"];
        var daysEn = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
        root.clockText = (root.isRo ? daysRo[d.getDay()] : daysEn[d.getDay()]) + " " + d.getDate() + " · " + hh + ":" + mm;
    }

    FileView {
        path: Quickshell.env("HOME") + "/.config/ryoku/subshells/noctalia-nomarchy/settings.json"
        watchChanges: true
        printErrors: false
        onFileChanged: reload()
        adapter: JsonAdapter {
            id: settings
            property bool launcherButton: true
            property bool showTelemetry: true
            property bool showMediaCapsule: true
        }
    }

    Process {
        id: toolProbe
        command: [
            "bash", "-c",
            "g=''; command -v ryoku-gamming >/dev/null 2>&1 && g=ryoku-gamming; " +
            "a=''; command -v ryoku-ai-agents >/dev/null 2>&1 && a=ryoku-ai-agents || { command -v ryoni >/dev/null 2>&1 && a=ryoni; }; " +
            "printf '%s|%s' \"$g\" \"$a\""
        ]
        stdout: StdioCollector {
            onStreamFinished: {
                var p = String(this.text || "").trim().split("|");
                if (p.length >= 2) {
                    root.gamingCmd = p[0] || "";
                    root.aiCmd = p[1] || "";
                }
            }
        }
    }

    Process {
        id: mediaProbe
        command: ["bash", "-c", "playerctl metadata --format '{{artist}} - {{title}}' 2>/dev/null | head -c 46 || true"]
        stdout: StdioCollector {
            onStreamFinished: root.mediaTitle = String(this.text || "").trim()
        }
    }

    Timer {
        interval: 4000
        repeat: true
        running: root.visible
        triggeredOnStart: true
        onTriggered: {
            root.updateClock();
            if (settings.showMediaCapsule) mediaProbe.running = true;
        }
    }

    Component.onCompleted: {
        Ryoku.Shells.activeBarEdge = "top";
        Ryoku.StatsFeed.setActive(root.ownerId, true);
        toolProbe.running = true;
        root.updateClock();
    }
    Component.onDestruction: {
        Ryoku.StatsFeed.setActive(root.ownerId, false);
    }

    Style.StyleRect {
        anchors.fill: parent
        color: Ryoku.Theme.surface
        radius: Ryoku.Theme.designRadius(22, Ryoku.Theme.cuts.small)

        Row {
            anchors { left: parent.left; leftMargin: LithicTokens.space.s3; verticalCenter: parent.verticalCenter }
            spacing: LithicTokens.space.s2

            Plaque {
                visible: settings.launcherButton
                text: root.tr("Programe", "Programs")
                onClicked: Ryoku.ShellState.requestSurface("launcher", root.modelData.name)
            }

            Repeater {
                model: [1, 2, 3, 4, 5, 6]
                Plaque {
                    required property int modelData
                    text: String(modelData)
                    onClicked: {
                        root.activeWs = modelData;
                        Spawn.run(["hyprctl", "dispatch", "workspace", String(modelData)]);
                    }
                }
            }
        }

        // Capsulă dinamică Noctalia Media
        Style.StyleRect {
            visible: settings.showMediaCapsule
            anchors.centerIn: parent
            implicitWidth: Math.min(340, mediaRow.implicitWidth + 24)
            implicitHeight: 30
            color: Ryoku.Theme.surface2 || Ryoku.Theme.surface
            radius: Ryoku.Theme.designRadius(15, Ryoku.Theme.cuts.small)

            Row {
                id: mediaRow
                anchors.centerIn: parent
                spacing: 8
                Label {
                    text: root.mediaTitle !== "" ? ("♪ " + root.mediaTitle) : root.tr("Noctalia Nomarchy Pro", "Noctalia Nomarchy Pro")
                    inkRole: "fg"
                }
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: Spawn.run(["playerctl", "play-pause"])
            }
        }

        Row {
            anchors { right: parent.right; rightMargin: LithicTokens.space.s3; verticalCenter: parent.verticalCenter }
            spacing: LithicTokens.space.s2

            Plaque {
                visible: settings.showTelemetry
                text: "CPU " + Math.round(Ryoku.StatsFeed.cpuTempC || 0) + "° · GPU " + Math.round(Ryoku.StatsFeed.gpuTempC || 0) + "°"
            }

            Plaque {
                visible: root.hasGamingTool
                text: root.tr("Gaming", "Gaming")
                onClicked: Spawn.run(["ryoku-open", "Ryoku Gaming", root.gamingCmd, "perf", "high"])
            }

            Plaque {
                visible: root.hasAiTool
                text: "AI"
                onClicked: Spawn.run(["ryoku-open", "AI Hub", root.aiCmd])
            }

            Plaque {
                text: root.clockText !== "" ? root.clockText : "12:00"
                onClicked: root.controlOpen = !root.controlOpen
            }

            Plaque {
                text: root.tr("Control", "Control")
                onClicked: root.controlOpen = !root.controlOpen
            }
        }
    }

    // Centru de Control Stil Noctalia + Nomarchy
    PopupWindow {
        anchor.window: root
        anchor.rect.x: root.width - 330
        anchor.rect.y: root.height + 6
        visible: root.controlOpen
        implicitWidth: 320
        implicitHeight: controlCol.implicitHeight + 28
        color: "transparent"

        Style.StyleRect {
            anchors.fill: parent
            color: Ryoku.Theme.surface
            radius: Ryoku.Theme.designRadius(20, Ryoku.Theme.cuts.mid)

            Column {
                id: controlCol
                anchors { fill: parent; margins: 14 }
                spacing: 10

                Label {
                    text: root.tr("Centru de Control Noctalia", "Noctalia Control Center")
                    inkRole: "fg"
                }
                Label {
                    text: "CPU: " + Math.round(Ryoku.StatsFeed.cpuPct || 0) + "% · RAM: " + Math.round(Ryoku.StatsFeed.memPct || 0) + "%"
                    inkRole: "fg2"
                }
                Row {
                    spacing: 8
                    Plaque {
                        text: root.tr("Setări Ryoku", "Ryoku Settings")
                        onClicked: {
                            root.controlOpen = false;
                            Spawn.run(["ryoku-hub"]);
                        }
                    }
                    Plaque {
                        text: root.tr("Reîncarcă Bară", "Reload Shell")
                        onClicked: {
                            root.controlOpen = false;
                            Spawn.run(["omarchy-restart-shell"]);
                        }
                    }
                }
                Row {
                    spacing: 8
                    Plaque {
                        visible: root.hasGamingTool
                        text: root.tr("Mod Oprire Gaming", "Gaming Off")
                        onClicked: {
                            root.controlOpen = false;
                            Spawn.run([root.gamingCmd, "off"]);
                        }
                    }
                    Plaque {
                        text: root.tr("Închide", "Close")
                        onClicked: root.controlOpen = false
                    }
                }
            }
        }
    }
}
