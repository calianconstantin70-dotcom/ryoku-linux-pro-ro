import QtQuick
import QtQuick.Controls as Controls
import Quickshell
import Quickshell.Io
import qs.Commons
import "Model.js" as Model

Rectangle {
  id: root
  required property bool active
  required property var weather
  required property var bar
  readonly property color ink: bar.foreground
  readonly property color accent: Color.accent
  readonly property var hours: Model.rainHours(weather.dailyForecastReport, weather.clockNow)
  function tr(en, ja) { return weather.tr(en, ja) }

  // ---- JMA high-resolution nowcast: three hours of observations, then a
  //      60-minute forecast, both at ten-minute steps.
  property var mapData: null
  readonly property var frames: mapData && mapData.frames ? mapData.frames : []
  readonly property int nowIndex: {
    for (var i = frames.length - 1; i >= 0; i--) if (!frames[i].forecast) return i
    return 0
  }
  property int frameIndex: 0
  property bool playing: false
  readonly property var frame: frames.length ? frames[Math.min(frameIndex, frames.length-1)] : null
  property int zoom: 9
  property string mapError: ""
  property double lastFetch: 0
  property string fetchedKey: ""
  property bool fetchPending: false
  readonly property string requestKey: weather.jmaKey + "@" + zoom + "@" + Math.round(mapBox.width) + "x" + Math.round(mapBox.height)
  readonly property string placeName: weather.warningAreaName || weather.reportLocation
  radius: Style.space(12)
  color: Qt.alpha(accent, 0.07)
  border.width: 1; border.color: Qt.alpha(accent, 0.25)
  clip: true

  onActiveChanged: {
    if (active) refreshMap()
    else playing = false
  }
  onRequestKeyChanged: if (active) Qt.callLater(refreshMap)
  // A new location invalidates the old map rather than showing it under the new name.
  Connections {
    target: root.weather
    function onJmaKeyChanged() { root.mapData = null; root.playing = false; root.frameIndex = 0; root.mapError = "" }
  }
  Timer {
    interval: root.frameIndex === root.frames.length-1 ? 2000 : root.frameIndex === root.nowIndex ? 1400 : 600
    running: root.active && root.playing && root.frames.length > 1
    repeat: true
    onTriggered: root.frameIndex = (root.frameIndex+1) % root.frames.length
  }
  function refreshMap() {
    if (!active || !weather.jmaCovered) return
    if (mapFetch.running) { fetchPending = true; return }
    if (fetchedKey === requestKey && Date.now()-lastFetch < 300000) return
    mapError = ""
    fetchedKey = requestKey
    mapFetch.command = ["python3", weather.jmaHelper, "radar", String(weather.jmaPoint.latitude), String(weather.jmaPoint.longitude),
      String(Math.round(mapBox.width)), String(Math.round(mapBox.height)), String(zoom)]
    mapFetch.running = true
  }
  function control(action) {
    if (action === "play" && frames.length > 1) {
      if (frameIndex === frames.length - 1) frameIndex = 0
      playing = true
    } else if (action === "pause") playing = false
    else if (action === "live") { playing = false; frameIndex = nowIndex }
    else if (action === "zoomin") setZoom(zoom + 1)
    else if (action === "zoomout") setZoom(zoom - 1)
  }
  function setZoom(value) {
    zoom = Math.max(7, Math.min(10, value))
  }
  Timer { interval: 300000; running: root.active; repeat: true; onTriggered: root.refreshMap() }
  Process {
    id: mapFetch
    stdout: StdioCollector {
      onStreamFinished: {
        try {
          var result = JSON.parse(text)
          if (result.error) root.mapError = root.tr("Radar indisponibil. Încearcă din nou în curând.", "レーダーを取得できません。しばらくしてから再試行してください。")
          else if (result.tiles && result.tiles.length && result.frames && result.frames.length) {
            var wasLive = !root.mapData || root.frameIndex === root.nowIndex
            root.mapData = result
            if (wasLive || root.frameIndex >= result.frames.length) {
              root.playing = false
              root.frameIndex = root.nowIndex
            }
            root.lastFetch = Date.now()
          }
          else if (!result.outside) root.mapError = root.tr("Radar indisponibil", "レーダーを取得できません")
        } catch(e) { root.mapError = root.tr("Radar indisponibil", "レーダーを取得できません") }
      }
    }
    onExited: function(code) {
      if (code !== 0) root.mapError = root.tr("Radar indisponibil", "レーダーを取得できません")
      if (root.fetchPending) { root.fetchPending = false; Qt.callLater(root.refreshMap) }
    }
  }

  // Decorative rainfall is confined to the forecast cards, away from map observations.
  Item {
    x: Style.space(12); y: Style.space(34)
    width: parent.width-Style.space(24); height: Style.space(94)
    clip: true
    Repeater {
      model: 32
      Rectangle {
        required property int index
        x: (index*79 % 607)/608 * parent.width
        width: Style.space(1); height: Style.space(9 + index%5*3)
        rotation: 16; color: root.accent; opacity: 0.08 + (index%4)*0.025
        property real fall: 0
        y: fall * (parent.height+40)-25
        NumberAnimation on fall {
          from: 0; to: 1; duration: 750 + (index*131)%1100
          loops: Animation.Infinite; running: root.active && root.weather.animations
        }
      }
    }
  }
  Text {
    x: Style.space(16); y: Style.space(13)
    text: root.tr("PROGNOZĂ PLOAIE", "雨の見通し"); color: root.accent
    font.family: root.bar.fontFamily; font.pixelSize: Style.font.bodySmall; font.bold: true; font.letterSpacing: 1.5
  }
  Row {
    x: Style.space(16); y: Style.space(38); width: parent.width-Style.space(32)
    Repeater {
      model: root.hours
      Column {
        required property var modelData
        required property int index
        width: parent.width/2; spacing: Style.space(3)
        Text {
          text: (index === 0 ? root.tr("ORA ACEASTA", "この1時間") : root.tr("ORA URMĂTOARE", "次の1時間")) + " · " + modelData.time
          color: Qt.alpha(root.ink,0.65); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption; font.letterSpacing: 1
        }
        Text {
          text: modelData.rain === null ? "—" : modelData.rain + "%"
          color: root.ink; font.family: root.bar.fontFamily; font.pixelSize: Style.space(36); font.bold: true
        }
        Text { text: root.tr("șanse de ploaie", "降水確率"); color: Qt.alpha(root.ink,0.55); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption }
      }
    }
  }
  Rectangle {
    id: mapBox
    x: Style.space(16); y: Style.space(137)
    width: parent.width-Style.space(32); height: Style.space(208)
    color: "#101525"; clip: true
    // Tile positions are computed by jma.py for this exact box size, centred on the location.
    Repeater {
      model: root.mapData ? root.mapData.tiles : []
      Image {
        required property var modelData
        x: modelData.x; y: modelData.y; width: 256; height: 256
        source: modelData.base; asynchronous: true; opacity: 0.55
      }
    }
    // One radar layer; frames are small local PNGs, so synchronous loads swap without blank tiles.
    Repeater {
      model: root.mapData ? root.mapData.tiles : []
      Image {
        required property var modelData
        required property int index
        x: modelData.x; y: modelData.y; width: 256; height: 256
        source: root.frame && root.frame.images[index] ? root.frame.images[index] : ""
        asynchronous: false; cache: true; smooth: false
        opacity: 0.85
      }
    }
    // Location marker with a sonar ping.
    Repeater {
      model: 2
      Rectangle {
        id: ping
        required property int index
        property real t: 0
        visible: !!root.mapData
        anchors.centerIn: parent; width: Style.space(11); height: width; radius: width/2
        color: "transparent"; border.width: 2; border.color: root.accent
        scale: 1 + t * 3.2; opacity: (1 - t) * 0.9
        SequentialAnimation on t {
          loops: Animation.Infinite; running: root.active && root.weather.animations && !!root.mapData
          PauseAnimation { duration: ping.index * 900 }
          NumberAnimation { from: 0; to: 1; duration: 1800; easing.type: Easing.OutCubic }
          PauseAnimation { duration: (1 - ping.index) * 900 }
        }
      }
    }
    Rectangle {
      visible: !!root.mapData
      anchors.centerIn: parent; width: Style.space(11); height: width; radius: width/2
      color: root.accent; border.width: 2; border.color: "white"
    }
    Rectangle {
      x: Style.space(8); y: Style.space(8)
      width: Math.min(locationText.implicitWidth+Style.space(16), parent.width-Style.space(90)); height: Style.space(24)
      radius: Style.space(4); color: "#dc101525"
      Text {
        id: locationText; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width-Style.space(16)); elide: Text.ElideRight
        text: (root.placeName ? root.placeName + " · " : "") + root.tr("RADAR JMA NOWCAST", "気象庁 高解像度降水ナウキャスト")
        color: root.ink; font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
      }
    }
    Rectangle {
      visible: !!root.frame && root.frame.forecast
      x: Style.space(8); y: Style.space(38)
      width: forecastBadge.implicitWidth+Style.space(14); height: Style.space(22)
      radius: Style.space(4); color: Qt.alpha(root.accent, 0.85)
      Text {
        id: forecastBadge; anchors.centerIn: parent
        text: root.frame && root.mapData ? root.tr("PROGNOZĂ +", "予報 +") + Math.round((root.frame.time - root.mapData.observed)/60) + root.tr(" min", "分") : ""
        color: "white"; font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption; font.bold: true
      }
    }
    Column {
      visible: !!root.mapData
      anchors.right: parent.right; anchors.rightMargin: Style.space(8); y: Style.space(8)
      spacing: Style.space(4)
      Repeater {
        model: [{label: "+", step: 1, name: root.tr("Mărește", "拡大")}, {label: "−", step: -1, name: root.tr("Micșorează", "縮小")}]
        Rectangle {
          required property var modelData
          readonly property bool usable: modelData.step > 0 ? root.zoom < 10 : root.zoom > 7
          width: Style.space(24); height: width; radius: Style.space(4)
          color: zoomHover.hovered && usable ? Qt.alpha(root.accent, 0.5) : "#dc101525"
          activeFocusOnTab: usable
          border.width: activeFocus ? 1 : 0; border.color: root.accent
          Accessible.role: Accessible.Button; Accessible.name: modelData.name
          Keys.onReturnPressed: root.setZoom(root.zoom + modelData.step)
          Keys.onSpacePressed: root.setZoom(root.zoom + modelData.step)
          Text {
            anchors.centerIn: parent; text: parent.modelData.label
            color: parent.usable ? root.ink : Qt.alpha(root.ink, 0.35); font.pixelSize: Style.font.body; font.bold: true
          }
          HoverHandler { id: zoomHover; cursorShape: parent.usable ? Qt.PointingHandCursor : Qt.ArrowCursor }
          TapHandler { enabled: parent.usable; onTapped: root.setZoom(root.zoom + parent.modelData.step) }
        }
      }
    }
    Text {
      visible: !root.mapData
      anchors.centerIn: parent; width: parent.width-Style.space(32); horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
      text: !root.weather.jmaCovered
        ? root.tr("Radarul de ploaie acoperă doar Japonia. Alege un oraș japonez pentru a-l vedea.", "雨雲レーダーは日本国内のみ対応しています。国内の市区町村を選んでください。")
        : root.mapError || root.tr("Se încarcă radarul de ploaie JMA…", "雨雲レーダーを読み込み中…")
      color: root.ink; font.family: root.bar.fontFamily; font.pixelSize: Style.font.bodySmall
    }
    Rectangle {
      anchors.bottom: parent.bottom; width: parent.width; height: Style.space(22)
      color: "#dc101525"
      Text {
        anchors.centerIn: parent
        text: root.tr("Hartă: <a style='color: #aaa5f0' href='https://maps.gsi.go.jp/development/ichiran.html'>GSI Tiles</a> · Radar: <a style='color: #aaa5f0' href='https://www.jma.go.jp/bosai/nowc/'>Agenția Meteorologică a Japoniei</a>",
                      "出典: <a style='color: #aaa5f0' href='https://maps.gsi.go.jp/development/ichiran.html'>地理院タイル</a> · <a style='color: #aaa5f0' href='https://www.jma.go.jp/bosai/nowc/'>気象庁 高解像度降水ナウキャスト</a>")
        textFormat: Text.RichText; onLinkActivated: function(link) { Qt.openUrlExternally(link) }
        color: root.ink; linkColor: root.accent; font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
      }
    }
  }
  Row {
    x: Style.space(16); y: Style.space(351)
    width: parent.width-Style.space(32); height: Style.space(34)
    spacing: Style.space(12)
    Controls.Button {
      width: Style.space(86); height: parent.height
      enabled: root.frames.length > 1
      text: root.playing ? root.tr("Ⅱ Pauză", "Ⅱ 停止") : root.tr("▶ Redă", "▶ 再生")
      Accessible.name: root.playing ? root.tr("Pune pe pauză radarul", "レーダー再生を停止") : root.tr("Pornește radarul", "レーダーを再生")
      onClicked: {
        if (!root.playing && root.frameIndex === root.frames.length-1) root.frameIndex = 0
        root.playing = !root.playing
      }
      background: Rectangle { radius: Style.space(5); color: Qt.alpha(root.accent, parent.down ? 0.3 : 0.15); border.width: parent.activeFocus ? 1 : 0; border.color: root.accent }
      contentItem: Text { text: parent.text; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; color: parent.enabled ? root.ink : Qt.alpha(root.ink,0.4); font.family: root.bar.fontFamily; font.pixelSize: Style.font.bodySmall }
    }
    Controls.Slider {
      id: timeline
      width: parent.width - Style.space(218); height: parent.height
      enabled: root.frames.length > 1
      from: 0; to: Math.max(1,root.frames.length-1); stepSize: 1
      snapMode: Controls.Slider.SnapAlways
      value: root.frameIndex
      Accessible.name: root.tr("Cronologie radar: observații apoi prognoză", "レーダーの時間軸: 実況から予報")
      onPressedChanged: if (pressed) root.playing = false
      onMoved: { root.playing = false; root.frameIndex = Math.round(value) }
      background: Rectangle {
        x: timeline.leftPadding; y: timeline.topPadding + timeline.availableHeight/2-height/2
        width: timeline.availableWidth; height: Style.space(4); radius: height/2
        color: Qt.alpha(root.accent,0.2)
        // Forecast part of the track is hatched lighter; the tick marks "now".
        Rectangle {
          x: parent.width * root.nowIndex / Math.max(1, root.frames.length-1); width: parent.width - x; height: parent.height
          radius: height/2; color: Qt.alpha(root.ink, 0.18); visible: root.frames.length > 1
        }
        Rectangle { width: timeline.visualPosition*parent.width; height: parent.height; radius: height/2; color: root.accent }
        Rectangle {
          visible: root.frames.length > 1
          x: parent.width * root.nowIndex / Math.max(1, root.frames.length-1) - width/2; y: -Style.space(5)
          width: 2; height: parent.height + Style.space(10); color: root.ink
        }
      }
      handle: Rectangle {
        x: timeline.leftPadding + timeline.visualPosition*(timeline.availableWidth-width)
        y: timeline.topPadding + timeline.availableHeight/2-height/2
        width: Style.space(12); height: width; radius: width/2; color: root.ink
        border.width: timeline.activeFocus ? 2 : 0; border.color: root.accent
      }
    }
    Column {
      width: Style.space(96); anchors.verticalCenter: parent.verticalCenter
      Text {
        text: root.frame ? Model.jstTime(root.frame.time) + " JST" : "—"
        color: root.ink; font.family: root.bar.fontFamily; font.pixelSize: Style.font.bodySmall; font.bold: !!root.frame && root.frameIndex === root.nowIndex
      }
      Text {
        text: !root.frame ? "" : root.frameIndex === root.nowIndex ? root.tr("cea mai recentă observație", "最新の実況") : root.frame.forecast ? root.tr("prognoză", "予報") : root.tr("observat", "実況")
        color: root.frame && root.frame.forecast ? root.accent : Qt.alpha(root.ink,0.6); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
      }
    }
  }
  Row {
    x: Style.space(16); y: Style.space(394); spacing: Style.space(3)
    Text {
      text: root.tr("PLOAIE mm/h ", "降水強度 mm/h "); color: Qt.alpha(root.ink,0.6); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
      anchors.verticalCenter: parent.verticalCenter
    }
    // JMA high-resolution nowcast palette; each swatch is labelled with its lower bound.
    Repeater {
      model: [{c: "#f2f2ff", t: "0", d: true}, {c: "#a0d2ff", t: "1", d: true}, {c: "#218cff", t: "5"}, {c: "#0041ff", t: "10"},
              {c: "#faf500", t: "20", d: true}, {c: "#ff9900", t: "30", d: true}, {c: "#ff2800", t: "50"}, {c: "#b40068", t: "80"}]
      Rectangle {
        required property var modelData
        width: Style.space(30); height: Style.space(16); radius: 2; color: modelData.c
        Text {
          anchors.centerIn: parent; text: parent.modelData.t
          color: parent.modelData.d ? "#1a1a1a" : "white"; font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
        }
      }
    }
  }
  Text {
    x: Style.space(16); y: Style.space(424)
    width: parent.width-Style.space(110); wrapMode: Text.Wrap
    text: {
      if (!root.mapData || !root.frames.length) return root.mapError
      var last = root.frames[root.frames.length-1]
      return (root.weather.clockNow/1000 - root.mapData.observed > 1800 ? root.tr("VECHI · ", "古いデータ · ") : "")
        + root.tr("Observat ", "実況 ") + Model.jstTime(root.frames[0].time) + "–" + Model.jstTime(root.mapData.observed)
        + (last.forecast ? root.tr(" · prognoză până la ", " · 予報 〜") + Model.jstTime(last.time) : "") + " JST"
        + (root.mapData.omittedFrames ? root.tr(" · unele cadre lipsesc", " · 一部の画像を取得できません") : "")
        + (root.mapError ? root.tr(" · actualizare eșuată", " · 更新に失敗") : "")
    }
    color: Qt.alpha(root.ink,0.6); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
  }
  Text {
    anchors.right: parent.right; anchors.rightMargin: Style.space(16); y: Style.space(424)
    visible: root.weather.jmaCovered
    text: mapFetch.running ? root.tr("Se încarcă…", "読み込み中…") : root.tr("Actualizează", "更新")
    color: root.accent; font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
    TapHandler { enabled: !mapFetch.running; onTapped: { root.lastFetch=0; root.fetchedKey=""; root.refreshMap() } }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
  }
}
