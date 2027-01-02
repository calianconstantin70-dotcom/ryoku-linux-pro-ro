import QtQuick
import qs.Commons
import "Model.js" as Model

Column {
  id: root
  required property var weather
  required property var bar
  readonly property color ink: bar.foreground
  readonly property color accent: Color.accent
  readonly property var hours: weather.hours
  property string expanded: ""
  function toggleDetail(section) {
    if (["sunrise", "sunset", "wind", "rain"].indexOf(section) < 0) return
    expanded = expanded === section ? "" : section
  }
  Connections {
    target: root.weather
    function onOpenedChanged() { if (!root.weather.opened) root.expanded = "" }
  }
  spacing: Style.space(14)

  function daily(key) { return Model.dailyValue(weather.dailyForecastReport, weather.todayLocal, key) }
  function sunTime(key) { var v = daily(key); return v ? String(v).slice(11, 16) : "—" }

  Rectangle {
    width: parent.width
    height: Style.space(214)
    radius: Style.space(12)
    gradient: Gradient {
      GradientStop { position: 0; color: Qt.alpha(root.accent, 0.13) }
      GradientStop { position: 1; color: Qt.alpha(root.accent, 0.025) }
    }
    border.width: 1
    border.color: Qt.alpha(root.accent, 0.18)

    Text {
      x: Style.space(16); y: Style.space(12)
      text: root.weather.tr("URMĂTOARELE 24 ORE", "24時間予報")
      font.family: root.bar.fontFamily; font.pixelSize: Style.font.bodySmall
      font.letterSpacing: 1.5; font.bold: true; color: root.ink
    }
    Text {
      anchors.right: parent.right; anchors.rightMargin: Style.space(16); y: Style.space(12)
      text: root.weather.tr("TEMP ", "気温 ") + root.weather.tempUnit + root.weather.tr("  /  PLOAIE %", "  /  降水確率 %")
      font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
      color: Qt.alpha(root.ink, 0.6)
    }
    Item {
      id: plot
      x: Style.space(16); y: Style.space(44)
      width: parent.width - Style.space(32); height: Style.space(146)
      property real reveal: root.weather.opened ? 1 : 0
      Behavior on reveal { enabled: root.weather.animations; NumberAnimation { duration: 650; easing.type: Easing.OutCubic } }
      onRevealChanged: curve.requestPaint()
      Canvas {
        id: curve
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Connections {
          target: root
          function onHoursChanged() { curve.requestPaint() }
          function onAccentChanged() { curve.requestPaint() }
        }
        onPaint: {
          var ctx = getContext("2d"); ctx.reset()
          var rows = root.hours, n = rows.length
          if (!n) return
          var temps = rows.filter(function(r) { return r.temp !== null }).map(function(r) { return r.temp })
          if (!temps.length) return
          var lo = Math.min.apply(null, temps) - 2, hi = Math.max.apply(null, temps) + 2
          ctx.save(); ctx.beginPath(); ctx.rect(0, 0, width * plot.reveal, height); ctx.clip()
          ctx.strokeStyle = Qt.alpha(root.ink, 0.10); ctx.lineWidth = 1
          for (var g = 0; g < 3; g++) { var gy = 20 + g * 30; ctx.beginPath(); ctx.moveTo(0,gy); ctx.lineTo(width,gy); ctx.stroke() }
          ctx.strokeStyle = root.accent; ctx.lineWidth = 2.5; ctx.lineJoin = "round"
          ctx.beginPath(); var started = false
          for (var i = 0; i < n; i++) {
            if (rows[i].temp === null) { started = false; continue }
            var x = (i + 0.5) * width / n, y = 22 + (hi - rows[i].temp)/(hi-lo) * 52
            if (!started) { ctx.moveTo(x,y); started = true } else ctx.lineTo(x,y)
          }
          ctx.stroke(); ctx.restore()
        }
      }
      Row {
        anchors.fill: parent
        Repeater {
          model: root.hours
          Item {
            required property var modelData
            required property int index
            width: plot.width / Math.max(1, root.hours.length); height: plot.height
            Text {
              anchors.horizontalCenter: parent.horizontalCenter; y: 0
              text: modelData.temp === null ? "—" : (index % 2 === 0 ? modelData.temp + "°" : "")
              color: root.ink; font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
            }
            Rectangle {
              anchors.horizontalCenter: parent.horizontalCenter
              y: Style.space(105) - height
              width: Math.min(Style.space(12), parent.width * 0.55)
              height: modelData.rain === null ? 0 : Style.space(28) * modelData.rain / 100 * plot.reveal
              radius: Style.space(3); color: Qt.alpha(root.accent, 0.45)
            }
            Text {
              anchors.horizontalCenter: parent.horizontalCenter; y: Style.space(107)
              text: modelData.rain === null ? "—" : (index % 2 === 0 ? modelData.rain + "%" : "")
              color: root.accent; font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
            }
            Text {
              anchors.horizontalCenter: parent.horizontalCenter; y: Style.space(129)
              text: index % 4 === 0 ? modelData.time : ""
              color: Qt.alpha(root.ink, 0.55); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
            }
          }
        }
      }
      Text {
        anchors.centerIn: parent; visible: !root.hours.length
        text: root.weather.tr("Prognoza pe ore indisponibilă · se reîncearcă automat", "1時間ごとの予報を取得できません · 自動で再試行します")
        color: Qt.alpha(root.ink, 0.6); font.family: root.bar.fontFamily; font.pixelSize: Style.font.bodySmall
      }
    }
  }

  Row {
    width: parent.width
    spacing: Style.space(10)
    Repeater {
      model: [
        {key: "sunrise", label: root.weather.tr("RĂSĂRIT", "日の出"), value: root.sunTime("sunrise"), icon: ""},
        {key: "sunset", label: root.weather.tr("APUS", "日の入り"), value: root.sunTime("sunset"), icon: ""},
        {key: "", label: root.weather.tr("UV MAX", "UV最大"), value: root.daily("uv_index_max") === null ? "—" : Number(root.daily("uv_index_max")).toFixed(1), icon: ""},
        {key: "wind", label: root.weather.tr("VÂNT", "風向"), value: Model.compass(root.weather.dailyForecastReport && root.weather.dailyForecastReport.current ? root.weather.dailyForecastReport.current.wind_direction_10m : null, root.weather.lang), icon: ""},
        {key: "rain", label: root.weather.tr("PRECIP.", "降水"), value: root.hours.length && root.hours[0].rain !== null ? root.hours[0].rain + "%" : "—", icon: ""}
      ]
      Rectangle {
        id: tile
        required property var modelData
        activeFocusOnTab: modelData.key !== ""
        Accessible.role: modelData.key ? Accessible.Button : Accessible.StaticText
        Accessible.name: modelData.label + " " + modelData.value
        Accessible.description: modelData.key ? root.weather.tr("Comută prognoza detaliată", "詳細予報を開閉") : root.weather.tr("Indice UV maxim zilnic", "本日の最大UV指数")
        Accessible.onPressAction: root.toggleDetail(modelData.key)
        Keys.onReturnPressed: root.toggleDetail(modelData.key)
        Keys.onSpacePressed: root.toggleDetail(modelData.key)
        border.width: root.expanded === modelData.key && modelData.key !== "" || activeFocus ? 1 : 0
        border.color: root.accent
        width: (root.width - Style.space(40)) / 5; height: Style.space(72)
        radius: Style.space(8); color: Qt.alpha(root.ink, hover.hovered ? 0.085 : 0.035)
        Behavior on color { ColorAnimation { duration: 160 } }
        HoverHandler { id: hover; cursorShape: tile.modelData.key ? Qt.PointingHandCursor : Qt.ArrowCursor }
        TapHandler { enabled: tile.modelData.key !== ""; onTapped: root.toggleDetail(tile.modelData.key) }
        Text {
          anchors.right: parent.right; anchors.rightMargin: Style.space(7)
          anchors.top: parent.top; anchors.topMargin: Style.space(4)
          visible: tile.modelData.key !== ""
          text: root.expanded === tile.modelData.key ? "−" : "+"
          color: root.accent; font.pixelSize: Style.font.bodySmall
        }
        Column {
          anchors.centerIn: parent; spacing: Style.space(7)
          Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: modelData.icon + "  " + modelData.label
            color: Qt.alpha(root.ink, 0.55); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
          }
          Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: modelData.value; color: root.ink
            font.family: root.bar.fontFamily; font.pixelSize: Style.font.title
          }
        }
      }
    }
  }
  function radarControl(action) { detailExpansion.radarControl(action) }
  DetailExpansion {
    id: detailExpansion
    width: parent.width
    section: root.expanded
    weather: root.weather
    bar: root.bar
  }
  Row {
    width: parent.width
    Text {
      width: parent.width / 2
      text: root.weather.tr("AZI + CINCI ZILE", "今日と5日間の予報")
      color: Qt.alpha(root.ink, 0.6); font.family: root.bar.fontFamily
      font.pixelSize: Style.font.caption; font.letterSpacing: 1.5
    }
    Text {
      width: parent.width / 2; horizontalAlignment: Text.AlignRight
      text: root.weather.updateLabel
      color: Qt.alpha(root.ink, 0.5); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
    }
  }
}
