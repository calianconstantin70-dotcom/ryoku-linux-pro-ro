import QtQuick
import Lithic
import Ryoku.Ui.Singletons
import shell.services as Ryoku
import shell.barkit as Style

Style.StyleRect {
    id: root
    property string query: ""
    property var entries: []
    signal queryEdited(string value)
    signal launchRequested(var entry)

    readonly property bool isRo: (Quickshell.env("LANG") || Qt.locale().name || "").toLowerCase().indexOf("ro") === 0
    readonly property string calcResult: {
        var q = String(root.query || "").trim();
        if (!q || !/^[0-9+\-*/().\s]+$/.test(q)) return "";
        if (!/[+\-*/]/.test(q)) return "";
        try {
            var val = Function('"use strict"; return (' + q + ');')();
            if (typeof val === "number" && isFinite(val)) return String(Math.round(val * 10000) / 10000);
        } catch (e) {}
        return "";
    }

    color: Ryoku.Theme.surface
    radius: Ryoku.Theme.designRadius(24, Ryoku.Theme.cuts.mid)
    clipContent: true

    Column {
        anchors { fill: parent; margins: LithicTokens.space.s4 }
        spacing: LithicTokens.space.s2

        Search {
            id: search
            width: parent.width
            placeholderText: root.isRo ? "Găsește programe sau calculează (ex. 1250*4.97)..." : "Find programs or calculate..."
            accessibleName: root.isRo ? "Găsește programe" : "Find programs"
            text: root.query
            onTextChanged: if (text !== root.query) root.queryEdited(text)
            Keys.onReturnPressed: {
                if (root.calcResult !== "") {
                    Spawn.run(["wl-copy", root.calcResult]);
                } else if (root.entries.length) {
                    root.launchRequested(root.entries[0]);
                }
            }
        }

        Plaque {
            visible: root.calcResult !== ""
            width: parent.width
            text: "= " + root.calcResult + (root.isRo ? "  (Enter / Click copiază)" : "  (Click copies)")
            onClicked: Spawn.run(["wl-copy", root.calcResult])
        }

        Repeater {
            model: root.entries.slice(0, 7)
            Plaque {
                required property var modelData
                width: parent.width
                text: modelData.name
                onClicked: root.launchRequested(modelData)
            }
        }

        Label {
            visible: root.entries.length === 0 && root.calcResult === ""
            text: root.isRo ? "Niciun program potrivit." : "No matching programs."
            inkRole: "fg2"
        }
    }
    function focusSearch() { search.forceActiveFocus(); }
}
