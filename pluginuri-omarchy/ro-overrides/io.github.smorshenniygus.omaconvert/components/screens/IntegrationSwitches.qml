pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import "../../services"
import "../ui"

// Omarchy integration, offered before a file is chosen. Each switch is
// opt-in and undone the same way.
ColumnLayout {
    id: root
    required property Theme theme
    required property Session session
    required property ConvertService service
    function prettyKeys(keys) {
        return String(keys || "").split(" + ").map(k => k === "PERIOD" ? "." : (k.length > 1 ? k[0] + k.slice(1).toLowerCase() : k)).join("+")
    }
    Layout.fillWidth: true
    visible: !root.service.inputPath && !root.service.result
    spacing: 2
    SectionLabel { theme: root.theme; text: "OMARCHY"; Layout.bottomMargin: 4 }
    CheckRow {
        theme: root.theme
        visible: root.service.openWith !== null
        checked: !!(root.service.openWith && root.service.openWith.enabled)
        label: "Afișează în „Deschide cu” și în găsirea programelor"
        onToggled: root.service.setOpenWith(!checked)
    }
    CheckRow {
        theme: root.theme
        visible: !!(root.service.hotkey && root.service.hotkey.available && (root.service.hotkey.enabled || root.service.hotkey.free))
        checked: !!(root.service.hotkey && root.service.hotkey.enabled)
        label: "Scurtătură tastatură"
        detail: root.prettyKeys(root.service.hotkey ? (root.service.hotkey.keys || root.service.hotkey.free) : "")
        onToggled: root.service.setHotkey(!checked)
    }
    CheckRow {
        theme: root.theme
        checked: root.session.prefs.offerRecordings
        label: "Oferă micșorarea înregistrărilor de ecran peste 10 MB"
        onToggled: root.session.prefs.offerRecordings = !root.session.prefs.offerRecordings
    }
    Hint {
        theme: root.theme
        Layout.topMargin: 4
        text: root.service.openWithError || root.service.hotkeyError
            || "Scurtătura este o linie marcată în ~/.config/hypr/bindings.lua. O înregistrare peste 10 MB primește o notificare care o deschide aici."
        color: root.service.openWithError || root.service.hotkeyError ? root.theme.urgent : root.theme.faint
    }
}
