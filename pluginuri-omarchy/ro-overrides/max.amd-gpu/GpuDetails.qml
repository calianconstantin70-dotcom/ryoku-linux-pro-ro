// Hero and meter layout adapted from dimapanov/omarchy-nvidia (MIT).
// See THIRD_PARTY.md for the original author and revision.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import qs.Commons
import qs.Commons as Commons
import qs.Ui
import "lib/Metrics.js" as Metrics

PanelKeyCatcher {
  id: root
  property var service: null
  property var device: null
  property var sample: null
  property string selectedId: "auto"
  property string statusText: ""
  property bool detailsExpanded: false
  readonly property var memorySample: service ? service.systemMemory : null
  readonly property var meters: [Metrics.systemMemoryMeter(memorySample)].concat(Metrics.meters(device, sample))
  // Device capabilities keep delegates stable across samples, allowing width
  // animations to run from the previous reading to the next one.
  readonly property var primaryKeys: {
    var keys = Metrics.meterKeys(device, true)
    keys.splice(keys.indexOf("utilization") === -1 ? 0 : 1, 0, "systemRam")
    return keys
  }
  readonly property var extraKeys: Metrics.meterKeys(device, false)
  readonly property bool showStatus: !device || !sample || sample.state !== "active"
    || Object.keys(sample.errors || {}).length > 0 || !!(service && service.lastError)
  signal deviceChosen(string id)
  signal cycleRequested(int direction)

  implicitHeight: column.implicitHeight
  onMoveRequested: function(dx, dy) {
    if (dx) cycleRequested(dx)
    else if (dy) scroll.contentY = Math.max(0, Math.min(Math.max(0, scroll.contentHeight - scroll.height),
      scroll.contentY + dy * Style.space(60)))
  }
  onTextKey: function(text) {
    if (text.toLowerCase() === "r" && service) service.rediscover()
    if (text.toLowerCase() === "d") detailsExpanded = !detailsExpanded
  }
  onActivateRequested: if (service) service.rediscover()
  onTabRequested: function(direction) { cycleRequested(direction) }

  Flickable {
    id: scroll
    anchors.fill: parent
    contentWidth: width
    contentHeight: column.implicitHeight
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { }

    ColumnLayout {
      id: column
      width: parent.width
      spacing: Style.space(14)

      RowLayout {
        Layout.fillWidth: true
        spacing: Style.space(14)
        Text {
          text: "\uDB82\uDCAE"
          textFormat: Text.PlainText
          color: Commons.Color.foreground
          font.family: Style.font.family
          font.pixelSize: Style.font.display
        }
        ColumnLayout {
          Layout.fillWidth: true
          spacing: Style.space(2)
          Text {
            text: Metrics.deviceTitle(root.device)
            textFormat: Text.PlainText
            color: Commons.Color.foreground
            font.family: Style.font.family
            font.pixelSize: Style.font.title
            font.bold: true
            elide: Text.ElideRight
            Layout.fillWidth: true
          }
          Text {
            text: root.device ? Metrics.summary(root.sample) : root.selectedId !== "auto" ? "GPU-UL SELECTAT ESTE OFFLINE" : "NICIUN GPU DETECTAT"
            textFormat: Text.PlainText
            color: Qt.darker(Commons.Color.foreground, 1.4)
            font.family: Style.font.family
            font.pixelSize: Style.font.caption
            font.bold: true
            font.letterSpacing: 1.2
            elide: Text.ElideRight
            Layout.fillWidth: true
          }
        }
      }

      Flow {
        visible: root.service !== null && (root.service.devices.length > 1 || root.selectedId !== "auto")
        Layout.fillWidth: true
        spacing: Style.space(6)
        Repeater {
          model: root.service ? [{id: "auto"}].concat(root.service.devices) : []
          delegate: CursorSurface {
            id: choice
            required property var modelData
            current: root.selectedId === modelData.id
            bordered: true
            width: Math.min(root.width, chip.implicitWidth + Style.space(16))
            height: Style.space(24)
            radius: height / 2
            Text {
              id: chip
              anchors.centerIn: parent
              width: Math.min(implicitWidth, choice.width - Style.space(16))
              text: choice.modelData.id === "auto" ? "Automat" : choice.modelData.id
              textFormat: Text.PlainText
              elide: Text.ElideRight
              font.family: Style.font.family
              font.pixelSize: Style.font.caption
              color: Commons.Color.foreground
            }
            MouseArea {
              anchors.fill: parent
              cursorShape: Qt.PointingHandCursor
              onClicked: root.deviceChosen(choice.modelData.id)
            }
          }
        }
      }

      Text {
        visible: root.showStatus
        text: root.statusText + (root.sample && root.sample.stale ? "\nUltimele citiri păstrate · vechi" : "")
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: Commons.Color.foreground
        font.family: Style.font.family
        font.pixelSize: Style.font.caption
        Layout.fillWidth: true
      }

      PanelSeparator { Layout.fillWidth: true }

      Repeater {
        model: root.primaryKeys
        delegate: GpuMeter {
          required property string modelData
          reading: Metrics.meterReading(root.meters, modelData)
          Layout.fillWidth: true
        }
      }

      RowLayout {
        Layout.fillWidth: true
        WidgetButton {
          text: root.detailsExpanded ? "MAI PUȚINE DETALII ⌃" : "MAI MULTE DETALII ⌄"
          fontSize: Style.font.caption
          foreground: Qt.darker(Commons.Color.foreground, 1.4)
          horizontalMargin: 0
          tooltipText: "RAM disponibil, zone memorie GPU, identitate dispozitiv și senzori suplimentari (D)"
          onPressed: root.detailsExpanded = !root.detailsExpanded
        }
        Item { Layout.fillWidth: true }
        PanelActionButton {
          iconText: "↻"
          tooltipText: "Redescoperă GPU-uri (R)"
          enabled: root.service !== null
          onClicked: root.service.rediscover()
        }
        PanelActionButton {
          iconText: "×"
          tooltipText: "Închide (Esc)"
          onClicked: root.closeRequested()
        }
      }

      ColumnLayout {
        visible: root.detailsExpanded
        Layout.fillWidth: true
        spacing: Style.space(14)
        PanelSeparator { Layout.fillWidth: true }
        Text {
          text: "RAM sistem disponibil: " + (root.memorySample && root.memorySample.timestamp
            ? Metrics.bytes(root.memorySample.values.available) + (root.memorySample.stale ? " · vechi" : "") : "—")
            + "\nUtilizare estimată = total − disponibil."
            + (root.memorySample && root.memorySample.error ? "\nRAM: " + root.memorySample.error : "")
          textFormat: Text.PlainText
          wrapMode: Text.Wrap
          color: Qt.darker(Commons.Color.foreground, 1.4)
          font.family: Style.font.family
          font.pixelSize: Style.font.caption
          Layout.fillWidth: true
        }
        Repeater {
          model: root.extraKeys
          delegate: GpuMeter {
            required property string modelData
            reading: Metrics.meterReading(root.meters, modelData)
            Layout.fillWidth: true
          }
        }
        Text {
          text: root.device ? root.device.name + "\n" + root.device.id + " · " + root.device.driver
            + (root.sample && root.sample.timestamp ? "\nActualizat " + new Date(root.sample.timestamp).toLocaleTimeString() : "") : "Niciun dispozitiv selectat"
          textFormat: Text.PlainText
          wrapMode: Text.WrapAnywhere
          color: Qt.darker(Commons.Color.foreground, 1.4)
          font.family: Style.font.family
          font.pixelSize: Style.font.caption
          Layout.fillWidth: true
        }
      }

      Text {
        text: "Pe APU-uri, CPU/GPU împart RAM-ul și alimentarea SoC.\nVRAM/GTT descriu zonele de memorie alocate de driver."
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        font.family: Style.font.family
        font.pixelSize: Style.font.caption
        color: Qt.darker(Commons.Color.foreground, 1.5)
        Layout.fillWidth: true
      }
    }
  }
}
