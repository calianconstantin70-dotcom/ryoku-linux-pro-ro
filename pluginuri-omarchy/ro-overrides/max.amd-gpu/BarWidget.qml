import QtQuick
import Quickshell
import qs.Commons
import qs.Commons as Commons
import qs.Ui
import "lib/Metrics.js" as Metrics

Panel {
  id: root
  moduleName: "max.amd-gpu"
  manageIpc: false

  readonly property var gpuService: bar && bar.shell ? bar.shell.serviceFor(moduleName) : null
  property var registeredService: null
  readonly property var options: Metrics.settings(settings)
  readonly property var device: gpuService ? Metrics.selectDevice(gpuService.devices, options.deviceId) : null
  readonly property var sample: gpuService && device ? gpuService.readings[device.id] || null : null
  readonly property string statusText: !gpuService ? "AMD GPU necesită bara nativă Omarchy"
    : gpuService.lastError ? gpuService.lastError
    : !device ? (options.deviceId === "auto" ? "Niciun AMD GPU detectat" : "GPU-ul selectat este deconectat")
    : Metrics.stateLabel(sample ? sample.state : "loading") + (sample && sample.state === "active" && Object.keys(sample.errors || {}).length ? " · unele citiri indisponibile" : "")
  readonly property bool vertical: bar ? bar.vertical : false

  implicitWidth: button.implicitWidth
  implicitHeight: button.implicitHeight

  function syncConsumer() {
    if (registeredService && registeredService !== gpuService) registeredService.detach(root)
    registeredService = gpuService
    if (registeredService) registeredService.attach(root, settings, opened)
  }

  function chooseDevice(id) {
    if (bar && bar.shell) bar.shell.updateEntryInline(moduleName, {deviceId: id})
  }

  function cycleDevice(direction) {
    if (!gpuService || !gpuService.devices.length) return
    var choices = ["auto"].concat(gpuService.devices.map(function(d) { return d.id }))
    var index = choices.indexOf(options.deviceId)
    chooseDevice(choices[(Math.max(0, index) + direction + choices.length) % choices.length])
  }

  onGpuServiceChanged: syncConsumer()
  onSettingsChanged: syncConsumer()
  onOpenedChanged: syncConsumer()
  Component.onCompleted: syncConsumer()
  Component.onDestruction: if (registeredService) registeredService.detach(root)

  WidgetButton {
    id: button
    bar: root.bar
    labelVisible: false
    hasVisualContent: true
    fixedWidth: root.vertical ? -1 : contents.implicitWidth + Style.space(12)
    fixedHeight: root.vertical ? Style.bar.iconSlot : -1
    active: root.opened
    useActiveColor: false
    dimmed: !root.sample || root.sample.state !== "active"
    tooltipText: (root.device ? root.device.name + "\n" : "") + root.statusText
    onPressed: function(mouseButton) {
      if (mouseButton === Qt.MiddleButton) { if (root.gpuService) root.gpuService.rediscover() }
      else root.toggle()
    }

    Row {
      id: contents
      anchors.centerIn: parent
      spacing: Style.space(4)
      BarIconButton {
        text: "\uDB82\uDCAE"
        interactive: false
        pressable: false
        foreground: button.foreground
        fontFamily: button.fontFamily
        anchors.verticalCenter: parent.verticalCenter
      }
      Text {
        visible: root.options.showLabel && !root.vertical
        text: Metrics.barLabel(root.sample, root.options.labelMetric)
        textFormat: Text.PlainText
        color: button.foreground
        font.family: button.fontFamily
        font.pixelSize: button.fontSize
        anchors.verticalCenter: parent.verticalCenter
      }
    }
  }

  KeyboardPanel {
    id: popup
    anchorItem: root
    owner: root
    bar: root.bar
    open: root.opened
    contentWidth: fittedContentWidth(Style.space(340))
    contentHeight: fittedContentHeight(detailsLoader.item ? detailsLoader.item.implicitHeight : 0, Style.space(520))
    focusTarget: detailsLoader.item
    Loader {
      id: detailsLoader
      anchors.fill: parent
      active: root.opened
      sourceComponent: Component {
        GpuDetails {
          service: root.gpuService
          device: root.device
          sample: root.sample
          selectedId: root.options.deviceId
          statusText: root.statusText
          onDeviceChosen: function(id) { root.chooseDevice(id) }
          onCloseRequested: root.close()
          onCycleRequested: function(direction) { root.cycleDevice(direction) }
        }
      }
    }
  }
}
