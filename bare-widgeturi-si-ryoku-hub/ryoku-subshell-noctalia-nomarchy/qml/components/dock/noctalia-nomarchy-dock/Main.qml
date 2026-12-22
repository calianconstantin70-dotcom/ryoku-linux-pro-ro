import QtQuick
import Quickshell
import Quickshell.Wayland
import Lithic
import shell.services as Ryoku
import shell.barkit as Style

Item {
    id: root
    required property var screen
    property bool surfaceVisible: true
    property bool stageEditing: false
    readonly property var surface: panel
    readonly property bool isRo: (Quickshell.env("LANG") || Qt.locale().name || "").toLowerCase().indexOf("ro") === 0

    PanelWindow {
        id: panel
        screen: root.screen
        visible: root.surfaceVisible
        color: "transparent"
        implicitWidth: Math.max(260, buttons.implicitWidth + LithicTokens.space.s4 * 2)
        implicitHeight: 56
        anchors.bottom: true
        margins.bottom: 8
        WlrLayershell.namespace: "noctalia-nomarchy-dock"

        Style.StyleRect {
            anchors.fill: parent
            color: Ryoku.Theme.surface
            radius: Ryoku.Theme.designRadius(22, Ryoku.Theme.cuts.small)

            Row {
                id: buttons
                anchors.centerIn: parent
                spacing: LithicTokens.space.s2

                Plaque {
                    text: root.isRo ? "Programe" : "Programs"
                    onClicked: Ryoku.ShellState.requestSurface("launcher", root.screen.name)
                }

                Repeater {
                    model: DesktopEntries.applications.values.filter(app => !app.noDisplay).slice(0, 6)
                    Plaque {
                        required property var modelData
                        text: modelData.name
                        onClicked: Ryoku.AppLaunch.run(modelData)
                    }
                }
            }
        }
    }
}
