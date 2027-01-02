import QtQuick
import Quickshell
import qs.Ui

BarWidget {
  id: root
  moduleName: "panelbtn.omaconvert"
  implicitWidth: button.implicitWidth
  implicitHeight: button.implicitHeight

  WidgetButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    text: "\u{F04E1}"
    tooltipText: "OmaConvert — Conversie & compresie media"
    onPressed: function(_mouseButton) {
      Quickshell.execDetached(["omarchy-shell", "shell", "toggle", "io.github.smorshenniygus.omaconvert"])
    }
  }
}
