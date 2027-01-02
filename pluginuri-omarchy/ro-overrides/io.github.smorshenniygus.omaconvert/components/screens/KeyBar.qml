pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import "../../services"
import "../ui"

// Key bar: what the keys do on the screen showing right now.
Rectangle {
    id: root
    required property Theme theme
    required property Session session
    // [key, hint] pairs for the result screen, from the window's actions.
    property var resultKeys: []
    Layout.fillWidth: true
    implicitHeight: keyRow.implicitHeight + 14
    color: root.theme.alpha(root.theme.fg, 0.03)
    Rectangle { width: parent.width; height: 1; color: root.theme.line }
    RowLayout {
        id: keyRow
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 16
        Repeater {
            model: ({
                empty: [["⏎", "răsfoiește"], ["ctrl v", "lipește"], ["trage", "un fișier"]],
                recipes: [["↑↓", "alege"], ["⏎", "convertește"], ["alt " + (root.session.matched.rows.length > 1 ? "1–" + Math.min(9, root.session.matched.rows.length) : "1"), "alege"], ["ctrl d", root.session.activePinned ? "anulează fixarea" : "fixează"], ["ctrl ,", "setări"]],
                settings: [["tab", "câmpul următor"], ["←→", "alege"], ["ctrl d", root.session.activePinned ? "anulează fixarea" : "fixează"], ["ctrl ⏎", "convertește"]],
                converting: [],
                result: root.resultKeys
            })[root.session.screen] || []
            delegate: Row {
                id: keyHint
                required property var modelData
                spacing: 5
                MonoText {
                    theme: root.theme
                    size: 0.833
                    text: keyHint.modelData[0]
                    color: root.theme.focus
                    font.bold: true
                }
                MonoText {
                    theme: root.theme
                    size: 0.833
                    text: keyHint.modelData[1]
                    color: root.theme.dim
                }
            }
        }
        Item { Layout.fillWidth: true }
        MonoText {
            theme: root.theme
            size: 0.833
            text: root.session.screen === "settings" ? "esc înapoi la rețete" : (root.session.screen === "converting" ? "esc anulează" : "esc închide")
            color: root.theme.faint
        }
    }
}
