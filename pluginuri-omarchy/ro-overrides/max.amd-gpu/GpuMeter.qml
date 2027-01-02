// Meter layout adapted from dimapanov/omarchy-nvidia, MIT, Dima Panov.
// See THIRD_PARTY.md and third_party/omarchy-nvidia-LICENSE.
import QtQuick
import qs.Commons
import qs.Commons as Commons
import qs.Ui

Column {
  id: root
  required property var reading
  property color foreground: Commons.Color.foreground
  property string fontFamily: Style.font.family
  readonly property bool reduceMotion: "reduceMotion" in Style ? Style.reduceMotion : false
  readonly property real fraction: reading.fraction === null ? 0 : reading.fraction
  spacing: Style.space(6)

  Item {
    width: parent.width
    implicitHeight: Math.max(label.implicitHeight, value.implicitHeight)

    PanelSectionHeader {
      id: label
      text: root.reading.label
      foreground: root.foreground
      fontFamily: root.fontFamily
      anchors.left: parent.left
      anchors.right: value.left
      anchors.rightMargin: Style.space(8)
      anchors.verticalCenter: parent.verticalCenter
      elide: Text.ElideRight
    }

    Text {
      id: value
      text: root.reading.value
      textFormat: Text.PlainText
      color: Qt.darker(root.foreground, root.reading.unavailable || root.reading.stale ? 1.8 : 1.4)
      font.family: root.fontFamily
      font.pixelSize: Style.font.caption
      font.bold: true
      anchors.right: parent.right
      anchors.rightMargin: Style.space(6)
      anchors.verticalCenter: parent.verticalCenter
      width: Math.min(implicitWidth, parent.width * 0.62)
      horizontalAlignment: Text.AlignRight
      elide: Text.ElideRight
    }
  }

  CursorSurface {
    id: track
    width: parent.width
    height: Style.space(18)
    bordered: true
    foreground: root.foreground
    radius: height / 2

    Rectangle {
      anchors.left: parent.left
      anchors.top: parent.top
      anchors.bottom: parent.bottom
      anchors.margins: Style.space(4)
      width: Math.max(0, parent.width - Style.space(8)) * root.fraction
      visible: !root.reading.unavailable && root.reading.fraction !== null && width > 0
      radius: Math.min(height / 2, width / 2)
      color: Commons.Color.accent
      opacity: root.reading.stale ? 0.4 : 1
      Behavior on width {
        enabled: root.visible && !root.reduceMotion && !root.reading.stale
        NumberAnimation { duration: 250; easing.type: Easing.OutCubic }
      }
    }

    Text {
      anchors.centerIn: parent
      visible: root.reading.fraction === null
      text: root.reading.trackText
      textFormat: Text.PlainText
      color: Qt.darker(root.foreground, 1.5)
      font.family: root.fontFamily
      font.pixelSize: Math.max(8, Style.font.caption - Style.space(2))
      font.letterSpacing: 0.5
      width: parent.width - Style.space(12)
      horizontalAlignment: Text.AlignHCenter
      elide: Text.ElideRight
    }
  }

  HoverHandler { id: hover }
  PanelToolTip {
    visible: hover.hovered
    text: root.reading.hint + (root.reading.stale ? " · citire veche" : "")
    fontFamily: root.fontFamily
    delay: 400
  }
}
