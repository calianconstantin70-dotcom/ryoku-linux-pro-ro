import QtQuick
import qs.Ui as Ui
import qs.Commons

Ui.BarIconButton {
  id: root
  property var shell: bar ? bar.shell : null
  property var manifest: null
  property var settings: ({})
  readonly property var service: shell ? shell.serviceFor("macondo.quickshare") : null
  property var effectsRegisteredService: null
  function registerEffectsAnchor() {
    var previous = effectsRegisteredService
    effectsRegisteredService = service
    if (previous && previous !== service && previous.panelAnchor === root) {
      previous.panelBar = null
      previous.panelAnchor = null
    }
    if (!service) return
    if (!bar && service.panelAnchor === root) {
      service.panelBar = null
      service.panelAnchor = null
    } else if (bar && (!service.panelAnchor || service.panelAnchor === root)) {
      service.panelBar = bar
      service.panelAnchor = root
    }
  }
  onServiceChanged: registerEffectsAnchor()
  onBarChanged: registerEffectsAnchor()
  Component.onCompleted: registerEffectsAnchor()
  Component.onDestruction: {
    var previous = effectsRegisteredService
    effectsRegisteredService = null
    if (previous && previous.panelAnchor === root) {
      previous.panelBar = null
      previous.panelAnchor = null
    }
  }
  Connections {
    target: root.effectsRegisteredService
    function onPanelAnchorChanged() { root.registerEffectsAnchor() }
  }
  readonly property bool incoming: service && service.transfers.some(function(t) {
    return t.direction === "inbound" && t.state === "waiting_acceptance"
  })
  readonly property bool awaitingPin: service && service.transfers.some(function(t) {
    return t.direction === "outbound" && t.state === "waiting_acceptance"
  })
  readonly property int activeTransfers: service ? service.transfers.filter(function(t) {
    return ["completed", "rejected", "cancelled", "failed"].indexOf(t.state) === -1
  }).length : 0
  function tr(en, es, ro) { return service ? service.tr(en, es, ro) : (ro || en) }
  readonly property string statusText: !service || !service.online ? tr("Quick Share: service disconnected", "Quick Share: servicio desconectado", "Quick Share: serviciu deconectat") :
    incoming ? tr("Quick Share: incoming request · check the PIN", "Quick Share: solicitud recibida · comprueba el PIN", "Quick Share: cerere primită · verifică PIN-ul") :
    awaitingPin ? tr("Quick Share: confirm the PIN", "Quick Share: pendiente de confirmar el PIN", "Quick Share: confirmă PIN-ul") :
    service.errorText !== "" ? tr("Quick Share: check the errors", "Quick Share: revisa los errores", "Quick Share: verifică erorile") :
    activeTransfers > 0 ? "Quick Share: " + activeTransfers + (activeTransfers === 1 ? tr(" active transfer", " transferencia activa", " transfer activ") : tr(" active transfers", " transferencias activas", " transferuri active")) :
    service.discoverable ? tr("Quick Share: visible", "Quick Share: visible", "Quick Share: vizibil") + " · " + service.remainingSeconds + " s" : tr("Quick Share: visibility off", "Quick Share: visibilidad desactivada", "Quick Share: vizibilitate oprită")
  Accessible.role: Accessible.Button
  Accessible.name: statusText
  text: "󰒗"
  foreground: incoming || awaitingPin ? (bar ? bar.urgent : Color.urgent) : (bar ? bar.barForeground : Color.foreground)
  opacity: service && service.online ? 1 : 0.5
  onPressed: function(buttonCode) {
    if (buttonCode === Qt.RightButton && service) service.refresh()
    else if (shell) {
      if (service) {
        service.panelBar = root.bar
        service.panelAnchor = root
      }
      shell.toggle("macondo.quickshare", "{}")
    }
  }
  HoverHandler {
    onHoveredChanged: {
      if (!root.bar) return
      if (hovered) root.bar.showTooltip(root, root.statusText)
      else root.bar.hideTooltip(root)
    }
  }
}
