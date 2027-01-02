import QtQuick
import QtQuick.Shapes
import qs.Commons
import "Model.js" as Model

// Wind card: compass over a live wind field, JMA Beaufort class, the next
// twelve hours, today's peaks and what the wind means on the street.
Rectangle {
  id: root
  required property bool active
  required property var weather
  required property var bar
  required property real entrance
  readonly property color ink: bar.foreground
  readonly property color accent: Color.accent
  readonly property string lang: weather.lang
  readonly property bool imperial: weather.useImperial
  function tr(en, ja) { return weather.tr(en, ja) }

  readonly property var report: weather.dailyForecastReport
  readonly property var current: report && report.current ? report.current : ({})
  readonly property var speedKmh: Model.numberOrNull(current.wind_speed_10m)
  readonly property var gustKmh: Model.numberOrNull(current.wind_gusts_10m)
  readonly property var direction: Model.numberOrNull(current.wind_direction_10m)
  readonly property var scale: Model.beaufort(speedKmh)
  readonly property var hours: Model.windHours(report, weather.clockNow, 24)
  function daily(key) { return Model.dailyValue(report, weather.todayLocal, key) }
  readonly property var peakScale: Model.beaufort(daily("wind_speed_10m_max"))
  readonly property real stripMax: hours.reduce(function(m, h) { return Math.max(m, h.gust || 0, h.speed || 0) }, 10)

  radius: Style.space(12)
  color: Qt.alpha(accent, 0.07)
  border.width: 1; border.color: Qt.alpha(accent, 0.25)
  clip: true

  Text {
    x: Style.space(16); y: Style.space(13)
    text: root.tr("VÂNT & RAFALE", "風・突風"); color: root.accent
    font.family: root.bar.fontFamily; font.pixelSize: Style.font.bodySmall; font.bold: true; font.letterSpacing: 1.5
  }
  Text {
    anchors.right: parent.right; anchors.rightMargin: Style.space(16); y: Style.space(13)
    text: !root.scale ? "—" : root.lang === "ja" ? "風力" + root.scale.force + " · " + root.scale.ja : "Forță " + root.scale.force + " · " + root.scale.en
    color: Qt.alpha(root.ink, 0.7); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
  }

  // ---- Scene: live wind field behind the compass and current reading.
  Item {
    id: scene
    x: Style.space(16); y: Style.space(36)
    width: parent.width - Style.space(32); height: Style.space(104)

    WindField {
      anchors.fill: parent
      direction: root.direction === null ? 0 : root.direction
      speed: root.speedKmh === null ? 0 : root.speedKmh / 3.6
      running: root.active && root.weather.animations
      color: root.accent
      opacity: root.entrance
    }

    Item {
      id: compass
      width: Style.space(100); height: width
      anchors.verticalCenter: parent.verticalCenter

      Rectangle {
        anchors.fill: parent; radius: width / 2
        color: Qt.alpha(root.accent, 0.06); border.width: 1; border.color: Qt.alpha(root.accent, 0.45)
      }
      Repeater {
        model: 36
        Rectangle {
          required property int index
          x: compass.width / 2 - width / 2; y: 2
          width: index % 9 === 0 ? 2 : 1; height: index % 9 === 0 ? 7 : 4
          color: Qt.alpha(root.ink, index % 9 === 0 ? 0.7 : 0.25)
          transform: Rotation { origin.x: width / 2; origin.y: compass.height / 2 - 2; angle: index * 10 }
        }
      }
      Repeater {
        model: [{a: 0, en: "N", ja: "北"}, {a: 90, en: "E", ja: "東"}, {a: 180, en: "S", ja: "南"}, {a: 270, en: "W", ja: "西"}]
        Text {
          required property var modelData
          readonly property real rr: compass.width / 2 - Style.space(17)
          x: compass.width / 2 + Math.sin(modelData.a * Math.PI / 180) * rr - width / 2
          y: compass.height / 2 - Math.cos(modelData.a * Math.PI / 180) * rr - height / 2
          text: root.lang === "ja" ? modelData.ja : modelData.en
          color: modelData.a === 0 ? root.ink : Qt.alpha(root.ink, 0.5)
          font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption; font.bold: modelData.a === 0
        }
      }
      // Needle points where the wind is blowing; it sweeps in from north and
      // trembles in proportion to how gusty the wind is.
      Item {
        id: needle
        anchors.centerIn: parent
        width: 60; height: 60
        visible: root.direction !== null
        property real sway: 0
        readonly property real swayAmount: root.gustKmh === null || root.speedKmh === null ? 1 : Math.max(1, Math.min(10, (root.gustKmh - root.speedKmh) / 3.6 * 1.4))
        NumberAnimation on sway { from: 0; to: Math.PI * 2; duration: 1700; loops: Animation.Infinite; running: root.active && root.weather.animations }
        rotation: ((root.direction === null ? 0 : root.direction) + 180) * root.entrance + Math.sin(sway) * swayAmount * Math.sin(sway * 2.3 + 1)
        Shape {
          anchors.fill: parent
          preferredRendererType: Shape.CurveRenderer
          ShapePath {
            strokeWidth: 0; strokeColor: "transparent"; fillColor: root.accent
            PathSvg { path: "M30 2 L37 18 L32 18 L32 30 L28 30 L28 18 L23 18 Z" }
          }
          ShapePath {
            strokeWidth: 0; strokeColor: "transparent"; fillColor: Qt.alpha(root.ink, 0.35)
            PathSvg { path: "M28 30 L32 30 L32 54 L30 58 L28 54 Z" }
          }
        }
      }
      Rectangle { anchors.centerIn: parent; width: 7; height: 7; radius: 3.5; color: root.ink }
    }

    Column {
      anchors.left: compass.right; anchors.leftMargin: Style.space(22)
      anchors.verticalCenter: parent.verticalCenter
      spacing: Style.space(3)
      Row {
        spacing: Style.space(8)
        Text {
          id: windMain
          text: Model.windUnits(root.speedKmh, root.lang, root.imperial).main
          color: root.ink; font.family: root.bar.fontFamily; font.pixelSize: Style.font.display; font.bold: true
        }
        Text {
          anchors.baseline: windMain.baseline
          text: Model.windUnits(root.speedKmh, root.lang, root.imperial).alt
          color: Qt.alpha(root.ink, 0.55); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
        }
      }
      Text {
        text: root.direction === null ? "—" : root.lang === "ja"
          ? Model.compass(root.direction, "ja") + "の風 · " + Math.round(root.direction) + "°"
          : "Din direcția " + Model.compass(root.direction, "en") + " · " + Math.round(root.direction) + "°"
        color: root.ink; font.family: root.bar.fontFamily; font.pixelSize: Style.font.body
      }
      Text {
        text: root.tr("Rafale ", "突風 ") + Model.windUnits(root.gustKmh, root.lang, root.imperial).main
        color: Qt.alpha(root.ink, 0.7); font.family: root.bar.fontFamily; font.pixelSize: Style.font.bodySmall
      }
      Text {
        text: !root.scale ? "" : root.lang === "ja" ? root.scale.effectJa : root.scale.effectEn
        color: Qt.alpha(root.ink, 0.55); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
      }
    }
  }

  // ---- Next twelve hours: flow arrow, speed bar with gust shadow, value.
  Text {
    x: Style.space(16); y: Style.space(148)
    text: root.tr("URMĂTOARELE 24 ORE · ", "24時間の風 · ") + (root.lang === "ja" ? "m/s" : root.imperial ? "mph" : "km/h") + root.tr(" · contur = rafale", " · 枠 = 突風")
    color: Qt.alpha(root.ink, 0.55); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption; font.letterSpacing: 1
  }
  Row {
    x: Style.space(16); y: Style.space(166)
    width: parent.width - Style.space(32); height: Style.space(66)
    Repeater {
      model: root.hours
      Item {
        required property var modelData
        required property int index
        width: parent.width / Math.max(1, root.hours.length); height: parent.height
        readonly property real show: Math.max(0, Math.min(1, root.entrance * 1.6 - index * 0.05))
        opacity: show
        Text {
          anchors.horizontalCenter: parent.horizontalCenter
          text: "↑"; visible: modelData.direction !== null
          rotation: ((modelData.direction || 0) + 180)
          color: root.accent; font.pixelSize: Style.font.body; font.bold: true
        }
        Rectangle {
          anchors.horizontalCenter: parent.horizontalCenter
          y: Style.space(40) - height
          width: Math.min(Style.space(10), parent.width * 0.45); radius: 2
          height: (modelData.gust || 0) / root.stripMax * Style.space(20) * parent.show
          color: "transparent"; border.width: 1; border.color: Qt.alpha(root.accent, 0.55)
        }
        Rectangle {
          anchors.horizontalCenter: parent.horizontalCenter
          y: Style.space(40) - height
          width: Math.min(Style.space(10), parent.width * 0.45); radius: 2
          height: (modelData.speed || 0) / root.stripMax * Style.space(20) * parent.show
          color: Qt.alpha(root.accent, 0.6)
        }
        Text {
          anchors.horizontalCenter: parent.horizontalCenter; y: Style.space(42)
          text: modelData.speed === null ? "—" : (index % 2 === 0 ? (root.lang === "ja" ? (modelData.speed / 3.6).toFixed(1)
            : String(Math.round(root.imperial ? modelData.speed * 0.621371 : modelData.speed))) : "")
          color: root.ink; font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
        }
        Text {
          anchors.horizontalCenter: parent.horizontalCenter; y: Style.space(55)
          text: index % 4 === 0 ? modelData.time : ""
          color: Qt.alpha(root.ink, 0.5); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
        }
      }
    }
  }
  Text {
    visible: !root.hours.length
    x: Style.space(16); y: Style.space(186)
    text: root.tr("Vânt orar indisponibil · se reîncearcă la următoarea actualizare", "1時間ごとの風を取得できません · 次回更新時に再試行")
    color: Qt.alpha(root.ink, 0.6); font.family: root.bar.fontFamily; font.pixelSize: Style.font.bodySmall
  }

  // ---- Today's peaks.
  Row {
    x: Style.space(16); y: Style.space(240); width: parent.width - Style.space(32)
    Repeater {
      model: [
        {label: root.tr("MAX AZI", "本日の最大風速"), value: Model.windUnits(root.daily("wind_speed_10m_max"), root.lang, root.imperial).main},
        {label: root.tr("RAFALĂ MAX", "最大瞬間風速"), value: Model.windUnits(root.daily("wind_gusts_10m_max"), root.lang, root.imperial).main},
        {label: root.tr("DIRECȚIE PRINCIPALĂ", "主な風向"), value: root.daily("wind_direction_10m_dominant") === null ? "—" : Model.compass(root.daily("wind_direction_10m_dominant"), root.lang)},
        {label: root.tr("FORȚĂ MAX", "最大風力"), value: !root.peakScale ? "—" : root.lang === "ja" ? root.peakScale.force + " · " + root.peakScale.ja : root.peakScale.force + " · " + root.peakScale.en}
      ]
      Column {
        required property var modelData
        width: parent.width / 4; spacing: Style.space(6)
        Text { text: modelData.label; color: Qt.alpha(root.ink, 0.55); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption }
        Text { text: modelData.value; color: root.ink; font.family: root.bar.fontFamily; font.pixelSize: Style.font.body }
      }
    }
  }
  Text {
    x: Style.space(16); y: Style.space(290)
    width: parent.width - Style.space(32); elide: Text.ElideRight
    text: root.tr("Azi · ", "本日 · ") + Model.windImpact(root.daily("wind_speed_10m_max") !== null ? root.daily("wind_speed_10m_max") : root.speedKmh,
                                                           root.daily("wind_gusts_10m_max") !== null ? root.daily("wind_gusts_10m_max") : root.gustKmh, root.lang)
    color: Qt.alpha(root.ink, 0.6); font.family: root.bar.fontFamily; font.pixelSize: Style.font.caption
  }
}
