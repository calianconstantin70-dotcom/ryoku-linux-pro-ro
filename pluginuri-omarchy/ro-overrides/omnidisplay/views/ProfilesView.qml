import QtQuick
import qs.Ui
import qs.Commons
import qs.Commons as Commons
import "../lib/Model.js" as Model
import "../lib/Profiles.js" as Profiles
import "../components"
import "../lib/Lua.js" as Lua

// The Profiles tab: one saved arrangement per set of displays, switched to
// automatically when that set is connected; the monitors.lua backups with
// restore; cleanup of what other display plugins left behind; the report.
Column {
  id: view

  required property var panel
  readonly property var service: panel.service
  readonly property color fg: panel.foreground
  readonly property string ff: panel.fontFamily
  readonly property color dim: panel.dim

  property string renaming: ""
  property string expanded: ""
  property string confirmDelete: ""
  property string confirmRestore: ""
  readonly property var connectedKey: Profiles.connectedKey(service.monitors)

  width: parent ? parent.width : 0
  spacing: Style.space(12)

  Component.onCompleted: service.loadBackups()

  function displaysText(p) {
    return p.displays.map(function(id) { return id.length > 28 ? id.substring(0, 26) + "…" : id }).join(" + ")
  }

  function stampText(stamp) {
    var d = new Date(Number(stamp) * 1000)
    return d.toLocaleString(Qt.locale(), "ddd d MMM yyyy  HH:mm:ss")
  }

  // ------------------------------------------------------------- current

  Section {
    separator: false
    title: "CONECTATE ACUM"
    trailing: view.service.autoProfiles ? "SCHIMBĂ AUTOMAT" : "COMUTARE AUTOMATĂ OPRITĂ"
    foreground: view.fg
    fontFamily: view.ff

    Toggle {
      width: parent.width
      label: "Folosește automat cel mai bun profil"
      description: "Potrivește ecranele conectate cu profilurile salvate la conectare, deconectare, reîncărcare și trezire. Oprit păstrează starea de pe ecran."
      checked: view.service.autoProfiles
      foreground: view.fg
      fontFamily: view.ff
      onClicked: view.service.setAutoProfiles(!view.service.autoProfiles)
    }

    Text {
      width: parent.width
      wrapMode: Text.WordWrap
      textFormat: Text.PlainText
      text: view.service.activeProfile
        ? "\"" + view.service.activeProfile.name + "\" este profilul pentru aceste ecrane. Păstrarea unei modificări îl actualizează."
        : "Aceste ecrane nu au profil încă. Păstrează o modificare sau salvează aranjamentul curent ca profil."
      color: view.fg
      font.family: view.ff
      font.pixelSize: Style.font.body
    }

    Row {
      visible: !view.service.activeProfile && !!view.service.nearestProfile
      width: parent.width
      spacing: Style.space(8)
      Text {
        width: parent.width - nearBtn.width - parent.spacing
        anchors.verticalCenter: parent.verticalCenter
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        text: view.service.nearestProfile ? "\"" + view.service.nearestProfile.name + "\" împarte ecrane cu acestea. Pornești de la setările lui?" : ""
        color: view.dim
        font.family: view.ff
        font.pixelSize: Style.font.caption
      }
      Button {
        id: nearBtn
        text: "Pornește de la el"
        bordered: true
        fontSize: Style.font.caption
        foreground: view.fg
        fontFamily: view.ff
        onClicked: view.service.startFromNearest()
      }
    }

    Row {
      visible: !view.service.activeProfile
      width: parent.width
      spacing: Style.space(8)
      TextField {
        id: newName
        width: parent.width - saveBtn.width - parent.spacing
        placeholderText: Profiles.suggestName(view.service.monitors)
        foreground: view.fg
        onActiveFocusChanged: view.panel.textEditing = activeFocus
        onAccepted: { view.service.saveCurrentAsProfile(text); text = ""; focus = false }
      }
      Button {
        id: saveBtn
        text: "Salvează"
        bordered: true
        foreground: view.fg
        fontFamily: view.ff
        onClicked: { view.service.saveCurrentAsProfile(newName.text); newName.text = ""; newName.focus = false }
      }
    }
  }

  // ------------------------------------------------------------ profiles

  Section {
    title: "PROFILURI"
    trailing: view.service.store.profiles.length ? String(view.service.store.profiles.length) : ""
    foreground: view.fg
    fontFamily: view.ff

    Text {
      visible: view.service.store.profiles.length === 0
      width: parent.width
      wrapMode: Text.WordWrap
      textFormat: Text.PlainText
      text: "Niciunul încă. Fiecare grup de ecrane pe care păstrezi o modificare primește un profil: birou, acasă, proiector."
      color: view.dim
      font.family: view.ff
      font.pixelSize: Style.font.caption
    }

    Repeater {
      model: view.service.store.profiles

      CursorSurface {
        id: card
        required property var modelData
        readonly property bool here: Profiles.sameSet(modelData.displays, view.connectedKey)
        readonly property bool inForce: !!view.service.activeProfile && view.service.activeProfile.id === modelData.id
        width: view.width
        implicitHeight: Math.max(cardCol.implicitHeight, Style.space(46)) + Style.space(16)
        current: here
        foreground: view.fg
        fill: Style.hoverFillFor(view.fg, Commons.Color.accent)
        currentFill: Style.selectedFillFor(view.fg, Commons.Color.accent)

        readonly property var match: Profiles.matchInfo(modelData, view.service.monitors)
        readonly property bool open: view.expanded === modelData.id

        // A small picture of the profile's arrangement.
        MonitorCanvas {
          id: thumb
          anchors.left: parent.left
          anchors.top: parent.top
          anchors.leftMargin: Style.space(8)
          anchors.topMargin: Style.space(8)
          width: Style.space(76)
          height: Style.space(46)
          interactive: false
          layout: Profiles.entriesFromProfile(card.modelData).filter(Model.isArrangeable)
          workspacePlan: []
          foreground: view.fg
          fontFamily: view.ff
        }

        MouseArea {
          anchors.fill: thumb
          cursorShape: Qt.PointingHandCursor
          onClicked: view.expanded = card.open ? "" : card.modelData.id
        }

        Column {
          id: cardCol
          anchors.left: thumb.right
          anchors.right: parent.right
          anchors.top: parent.top
          anchors.topMargin: Style.space(7)
          anchors.leftMargin: Style.space(10)
          anchors.rightMargin: Style.space(8)
          spacing: Style.space(4)

          Item {
            width: parent.width
            implicitHeight: Math.max(nameText.implicitHeight, actions.implicitHeight)

            Text {
              id: nameText
              visible: view.renaming !== card.modelData.id
              anchors.left: parent.left
              anchors.right: actions.left
              anchors.verticalCenter: parent.verticalCenter
              textFormat: Text.PlainText
              text: card.modelData.name + (card.inForce ? "  · in force" : card.here ? "  · for these displays" : "")
                    + "   " + card.match.score
              color: view.fg
              font.family: view.ff
              font.pixelSize: Style.font.body
              font.bold: card.here
              elide: Text.ElideRight
            }
            TextField {
              visible: view.renaming === card.modelData.id
              anchors.left: parent.left
              anchors.right: actions.left
              anchors.rightMargin: Style.space(6)
              anchors.verticalCenter: parent.verticalCenter
              text: card.modelData.name
              foreground: view.fg
              onVisibleChanged: if (visible) { forceActiveFocus(); selectAll() }
              onActiveFocusChanged: view.panel.textEditing = activeFocus
              onAccepted: { view.service.renameProfile(card.modelData.id, text); view.renaming = ""; view.panel.textEditing = false }
              Keys.onEscapePressed: { view.renaming = ""; view.panel.textEditing = false }
            }

            Row {
              id: actions
              anchors.right: parent.right
              anchors.verticalCenter: parent.verticalCenter
              spacing: Style.space(2)
              PanelActionButton {
                visible: card.here && !card.inForce
                iconText: "󰐊"
                tooltipText: "Folosește acest profil (cu numărătoare inversă)"
                foreground: view.fg
                onClicked: view.service.applyProfile(card.modelData.id)
              }
              PanelActionButton {
                iconText: "󰆏"
                tooltipText: "Duplică (copia devine activă pentru ajustări)"
                foreground: view.fg
                onClicked: view.service.duplicateProfile(card.modelData.id)
              }
              PanelActionButton {
                iconText: "󰏫"
                tooltipText: "Redenumește"
                foreground: view.fg
                onClicked: view.renaming = view.renaming === card.modelData.id ? "" : card.modelData.id
              }
              PanelActionButton {
                iconText: view.confirmDelete === card.modelData.id ? "󰄬" : "󰆴"
                tooltipText: view.confirmDelete === card.modelData.id ? "Clic din nou pentru ștergere" : "Șterge"
                foreground: view.confirmDelete === card.modelData.id ? Commons.Color.urgent : view.fg
                onClicked: {
                  if (view.confirmDelete === card.modelData.id) { view.service.deleteProfile(card.modelData.id); view.confirmDelete = "" }
                  else view.confirmDelete = card.modelData.id
                }
              }
            }
          }

          Text {
            width: parent.width
            textFormat: Text.PlainText
            text: view.displaysText(card.modelData)
            color: view.dim
            font.family: view.ff
            font.pixelSize: Style.font.caption
            elide: Text.ElideRight
          }

          Row {
            visible: card.modelData.displays.length > 1
            spacing: Style.space(6)
            Text {
              anchors.verticalCenter: parent.verticalCenter
              textFormat: Text.PlainText
              text: "Măsoară de la:"
              color: view.dim
              font.family: view.ff
              font.pixelSize: Style.font.caption
            }
            Dropdown {
              width: Style.space(220)
              showLabel: false
              foreground: view.fg
              fontFamily: view.ff
              value: card.modelData.anchor || ""
              options: [{ value: "", label: "Primul ecran" }].concat(card.modelData.displays.map(function(d) {
                return { value: d, label: d.length > 30 ? d.substring(0, 28) + "…" : d }
              }))
              onChanged: function(v) { view.service.setProfileAnchor(card.modelData.id, v) }
            }
          }

          Text {
            visible: Object.keys(card.modelData.variants || {}).length > 1
            textFormat: Text.PlainText
            text: "Aranjament propriu pentru: " + Object.keys(card.modelData.variants).map(function(m) { return Profiles.laptopModeLabel(m) }).join(", ")
            color: view.dim
            font.family: view.ff
            font.pixelSize: Style.font.caption
          }

          Row {
            spacing: Style.space(6)
            visible: card.modelData.displays.length > 1
            Text {
              anchors.verticalCenter: parent.verticalCenter
              textFormat: Text.PlainText
              text: "Laptop:"
              color: view.dim
              font.family: view.ff
              font.pixelSize: Style.font.caption
            }
            ButtonGroup {
              options: Profiles.LAPTOP_MODES.map(function(m) { return { value: m, label: Profiles.laptopModeLabel(m) } })
              value: card.modelData.laptop
              foreground: view.fg
              fontFamily: view.ff
              fontSize: Style.font.caption
              focusable: false
              onChanged: function(v) { view.service.setProfileLaptop(card.modelData.id, v) }
            }
          }

          Text {
            visible: card.modelData.workspaces.strategy !== "off"
            textFormat: Text.PlainText
            text: "Spații de lucru: " + card.modelData.workspaces.strategy + ", " + card.modelData.workspaces.count
            color: view.dim
            font.family: view.ff
            font.pixelSize: Style.font.caption
          }

          Text {
            textFormat: Text.PlainText
            text: card.open ? "Ascunde detalii" : "Detalii"
            color: Commons.Color.accent
            font.family: view.ff
            font.pixelSize: Style.font.caption
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: view.expanded = card.open ? "" : card.modelData.id }
          }

          // Details: when, how well it matches and why, its workspaces, and
          // a command to run after it is applied.
          Grid {
            visible: card.open
            width: parent.width
            columns: 2
            columnSpacing: Style.space(10)
            rowSpacing: Style.space(3)
            Repeater {
              model: {
                var p = card.modelData
                var rows = [["Actualizat", p.updated ? new Date(p.updated * 1000).toLocaleString(Qt.locale(), "yyyy-MM-dd HH:mm") : "—"],
                            ["Potrivire", (card.match.exact ? "exact · " : "") + "scor " + card.match.score]]
                for (var i = 0; i < card.match.reasons.length; i++) rows.push(["", card.match.reasons[i]])
                rows.push(["Ecrane", p.displays.length + " salvate · " + card.match.shared + " conectate"])
                var entries = Profiles.entriesFromProfile(p)
                var plan = Profiles.planWorkspaces(entries, p.workspaces)
                entries.filter(Model.isArrangeable).forEach(function(e) {
                  var mine = plan.filter(function(r) { return r.name === e.name }).map(function(r) { return r.workspace })
                  if (mine.length) rows.push([e.name, mine.join(", ")])
                })
                var flat = []
                rows.forEach(function(r) { flat.push({ t: r[0], k: true }); flat.push({ t: r[1], k: false }) })
                return flat
              }
              Text {
                required property var modelData
                width: modelData.k ? Style.space(70) : cardCol.width - Style.space(80)
                textFormat: Text.PlainText
                text: modelData.t
                color: modelData.k ? view.dim : view.fg
                font.family: view.ff
                font.pixelSize: Style.font.caption
                wrapMode: Text.WordWrap
              }
            }
          }

          Column {
            visible: card.open
            width: parent.width
            spacing: Style.space(3)
            Text {
              textFormat: Text.PlainText
              text: "După aplicare, rulează"
              color: view.dim
              font.family: view.ff
              font.pixelSize: Style.font.caption
            }
            TextField {
              width: parent.width
              text: card.modelData.postApply || ""
              placeholderText: "Nesetat (ex. o comandă care repornește ceva)"
              foreground: view.fg
              onActiveFocusChanged: view.panel.textEditing = activeFocus
              onAccepted: { view.service.setProfilePostApply(card.modelData.id, text); focus = false; view.panel.textEditing = false }
              Keys.onEscapePressed: { text = card.modelData.postApply || ""; focus = false; view.panel.textEditing = false }
            }
          }
        }
      }
    }
  }

  // ----------------------------------------------------- monitors.lua tidy

  Section {
    visible: view.service.foreignRules.length > 0
    title: "RĂMASE ÎN MONITORS.LUA"
    trailing: String(view.service.foreignRules.length)
    foreground: view.fg
    fontFamily: view.ff

    Text {
      width: parent.width
      wrapMode: Text.WordWrap
      textFormat: Text.PlainText
      text: "Alte plugin-uri de ecran au lăsat acestea. Integrarea scrie aranjamentul curent ca bloc OmniDisplay și le elimină, după o copie de rezervă."
      color: view.dim
      font.family: view.ff
      font.pixelSize: Style.font.caption
    }

    Repeater {
      model: view.service.foreignRules
      Text {
        required property var modelData
        width: view.width
        textFormat: Text.PlainText
        text: "• " + modelData.label + (modelData.kind === "rule" ? ": " + modelData.text.trim() : "")
        color: view.fg
        font.family: "monospace"
        font.pixelSize: Style.font.caption
        elide: Text.ElideRight
      }
    }

    Button {
      anchors.right: parent.right
      text: "Integrează în OmniDisplay"
      bordered: true
      foreground: view.fg
      fontFamily: view.ff
      onClicked: view.service.cleanupForeign(view.service.foreignRules)
    }
  }

  // ---------------------------------------------------- where kept goes

  Section {
    title: "UNDE SE SALVEAZĂ SETĂRILE"
    trailing: view.service.persistMode.toUpperCase()
    foreground: view.fg
    fontFamily: view.ff

    Text {
      width: parent.width
      wrapMode: Text.WordWrap
      textFormat: Text.PlainText
      text: view.service.persistMode === "state-file"
        ? "Un fișier în folderul toggles Omarchy (display-omnidisplay.lua); monitors.lua nu este editat. Conține toate profilurile pentru aplicare de la boot."
        : view.service.persistMode === "service-only"
          ? "Fără fișier: profilurile revin odată ce pornește shell-ul. Schimbă din setările widget-ului."
          : "Un bloc la finalul lui monitors.lua. Conține toate profilurile pentru aplicare de la boot."
      color: view.dim
      font.family: view.ff
      font.pixelSize: Style.font.caption
    }
    FieldRow {
      visible: view.service.staleMonitorsBlock
      label: "monitors.lua mai conține blocul OmniDisplay"
      labelRatio: 0.62
      foreground: view.fg
      fontFamily: view.ff
      Button {
        anchors.right: parent.right
        text: "Elimină-l"
        bordered: true
        fontSize: Style.font.caption
        foreground: view.fg
        fontFamily: view.ff
        onClicked: view.service.removeMonitorsBlock()
      }
    }
    FieldRow {
      visible: view.service.staleStateFile
      label: "Folderul toggles mai conține fișierul OmniDisplay"
      labelRatio: 0.62
      foreground: view.fg
      fontFamily: view.ff
      Button {
        anchors.right: parent.right
        text: "Elimină-l"
        bordered: true
        fontSize: Style.font.caption
        foreground: view.fg
        fontFamily: view.ff
        onClicked: view.service.removeStateFile()
      }
    }
  }

  // --------------------------------------------------------------- backups

  Section {
    title: "COPII DE REZERVĂ MONITORS.LUA"
    trailing: view.service.persistMode === "service-only" ? "NESCRIS (DOAR SERVICIU)" : (view.service.blockPresent ? "BLOC PREZENT" : "FĂRĂ BLOC ÎNCĂ")
    foreground: view.fg
    fontFamily: view.ff

    Text {
      visible: view.service.backups.length === 0
      width: parent.width
      textFormat: Text.PlainText
      text: "Niciuna încă. Se creează una înainte de fiecare salvare."
      color: view.dim
      font.family: view.ff
      font.pixelSize: Style.font.caption
    }

    Repeater {
      model: view.service.backups
      FieldRow {
        required property var modelData
        label: view.stampText(modelData.stamp)
        hint: modelData.size + " bytes"
        labelRatio: 0.7
        foreground: view.fg
        fontFamily: view.ff
        Button {
          anchors.right: parent.right
          text: view.confirmRestore === modelData.stamp ? "Confirmă" : "Restaurează"
          fontSize: Style.font.caption
          horizontalPadding: Style.spacing.sm
          bordered: true
          active: view.confirmRestore === modelData.stamp
          foreground: view.fg
          fontFamily: view.ff
          onClicked: {
            if (view.confirmRestore === modelData.stamp) { view.service.restoreBackup(modelData.stamp); view.confirmRestore = "" }
            else view.confirmRestore = modelData.stamp
          }
        }
      }
    }
  }

  // ---------------------------------------------------------------- help

  Section {
    title: "MENIU OMARCHY"
    foreground: view.fg
    fontFamily: view.ff
    Toggle {
      width: parent.width
      label: "Configurare › Ecrane în meniul Omarchy"
      description: "Adaugă un rând în ~/.config/omarchy/extensions/omarchy-menu.jsonc. Dezactivat îl elimină."
      checked: view.service.menuRowPresent
      foreground: view.fg
      fontFamily: view.ff
      onClicked: view.service.setMenuRow(!view.service.menuRowPresent)
    }
  }

  Section {
    title: "DEPANARE"
    foreground: view.fg
    fontFamily: view.ff

    Text {
      width: parent.width
      wrapMode: Text.WordWrap
      textFormat: Text.PlainText
      text: "Dacă o modificare te lasă fără ecran utilizabil, așteaptă: revine automat. Pentru anulare rapidă: omarchy-shell omnidisplay emergency"
      color: view.dim
      font.family: view.ff
      font.pixelSize: Style.font.caption
    }

    Button {
      anchors.right: parent.right
      text: "Copiază raport diagnostic"
      bordered: true
      foreground: view.fg
      fontFamily: view.ff
      onClicked: view.service.copyReport()
    }
  }
}
