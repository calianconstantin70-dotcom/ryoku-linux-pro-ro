import QtQuick
import Quickshell
import Quickshell.Io
import qs.Commons
import qs.Ui
import "Model.js" as Model
import "Japan.js" as Japan

Panel {
  id: root
  moduleName: "omarchy.weather"
  ipcTarget: "omarchy.weather"
  manageIpc: false

  property var anchorItem: null
  property bool openedFromHotkey: false

  // The bar tracks the widget mounted in its slot — BarWidget.qml — not this
  // nested panel. Everything the bar identifies a panel by has to be that
  // widget: the popout coordinator (and with it the open-panel dot under the
  // pill) compares against `slot.activeItem`, and switchPanelFrom looks the
  // slot up the same way.
  property var hostWidget: null
  readonly property var barIdentity: hostWidget || root

  function open() {
    openedFromHotkey = false
    setCenterHoverRevealSuppressed(false)
    root.controller.show()
    locationFile.reload()
    root.refresh()
  }

  function openFromHotkey() {
    openedFromHotkey = true
    root.controller.show()
    locationFile.reload()
    root.refresh()
    // Set after showing, not before: showing hands the popout coordinator
    // over, which closes whichever panel was open, and that close clears the
    // shared flag. Deferring means the panel taking over always wins, while
    // a handoff to a panel that does not manage the flag still leaves it
    // cleared rather than stuck on.
    Qt.callLater(function() {
      if (root.opened) setCenterHoverRevealSuppressed(true)
    })
  }

  function close() {
    setCenterHoverRevealSuppressed(false)
    if (root.editingLocation) root.cancelEditingLocation()
    root.controller.hide()
  }

  function toggle() {
    if (root.opened) root.close()
    else root.openFromHotkey()
  }

  function switchPanel(direction) {
    if (root.bar && typeof root.bar.switchPanelFrom === "function")
      return root.bar.switchPanelFrom(root.barIdentity, direction)
    return false
  }

  function setCenterHoverRevealSuppressed(value) {
    if (root.bar && typeof root.bar.setCenterHoverRevealSuppressed === "function")
      root.bar.setCenterHoverRevealSuppressed(value)
    else if (root.bar && "centerHoverRevealSuppressed" in root.bar)
      root.bar.centerHoverRevealSuppressed = value
  }

  // Parsed wttr.in j1 response. Kept on failure so stale data stays visible.
  property var report: null
  property var dailyForecastReport: null
  property double updatedAt: 0
  property double clockNow: Date.now()
  Timer { interval: 60000; running: true; repeat: true; onTriggered: root.clockNow = Date.now() }
  readonly property var hours: Model.hourlyRows(dailyForecastReport, clockNow, useImperial)
  // A warning glyph (nf-fa-warning) joins the pill for レベル3 warnings and above.
  readonly property string barLabel: (warningLevel >= 30 ? "\uf071  " : "") + label + (reportTempNum ? "  " + reportTempNum + "°" : "") + (hours.length && hours[0].rain !== null ? "  ·   " + hours[0].rain + "%" : "")
  readonly property string todayLocal: Model.localDate(dailyForecastReport, clockNow)
  readonly property string updateLabel: updatedAt ? ((clockNow - updatedAt > refreshMinutes * 120000 ? tr("NEACTUALIZAT · ", "古いデータ · ") : "") + tr("Actualizat ", "更新 ") + Qt.formatTime(new Date(updatedAt), "HH:mm")) : tr("Se așteaptă prognoza", "予報を待っています")

  // ---- Language. Stored beside weather.json; defaults to the desktop locale.
  property string lang: Model.languageFromLocale(Qt.locale().name)
  function tr(en, ja) { return lang === "ja" ? ja : en }
  // Animations switch (for low-end machines); saved with the language.
  property bool animations: true
  function savePreferences() {
    preferencesFile.setText(JSON.stringify({ language: lang, animations: animations }, null, 2) + "\n")
  }
  function setAnimations(value) {
    animations = value
    savePreferences()
    if (!value) {
      entranceAnim.stop(); tempCount.stop(); stampTimer.stop()
      entrance = 1
      hanko.stamp()
    }
  }
  function setLanguage(value) {
    if (value !== "ja" && value !== "en") return
    lang = value
    savePreferences()
    // Geocoded suggestions are language-specific.
    if (editingLocation) requestGeocode()
  }
  FileView {
    id: preferencesFile
    path: Quickshell.env("HOME") + "/.local/state/omarchy/settings/hakatamike-weather.json"
    atomicWrites: true
    printErrors: false
    onLoaded: root.applyPreferences()
  }
  // The file can finish loading before this panel's defaults are initialised,
  // which would then overwrite the saved values; applying again once the panel
  // is complete makes the saved choice win whichever happens first. Only
  // values actually present in the file are applied.
  Component.onCompleted: applyPreferences()
  function applyPreferences() {
    var prefs = Model.parsePreferences(preferencesFile.text())
    if (prefs.language) lang = prefs.language
    if (prefs.animations !== null) animations = prefs.animations
  }

  // ---- Japan data (JMA). Coordinates come from the configured location, else
  //      the area wttr.in detected. Radar and warnings cover Japan only.
  readonly property var jmaPoint: {
    var lat = parseFloat(String(configuredLocationState.latitude)), lon = parseFloat(String(configuredLocationState.longitude))
    if ((isNaN(lat) || isNaN(lon)) && areaInfo) {
      lat = parseFloat(String(areaInfo.latitude || ""))
      lon = parseFloat(String(areaInfo.longitude || ""))
    }
    return isNaN(lat) || isNaN(lon) ? null : { latitude: lat, longitude: lon }
  }
  readonly property bool jmaCovered: !!jmaPoint && Model.inJapan(jmaPoint.latitude, jmaPoint.longitude)
  readonly property string jmaKey: jmaPoint ? jmaPoint.latitude.toFixed(4) + "," + jmaPoint.longitude.toFixed(4) : ""
  readonly property string jmaHelper: decodeURIComponent(Qt.resolvedUrl("jma.py").toString().replace("file://", ""))
  property var warningReport: null
  property bool warningFailed: false
  property var nowcast: null
  readonly property int warningLevel: jmaCovered ? Model.maxWarningLevel(warningReport) : 0
  readonly property string warningAreaName: warningReport ? (lang === "ja" ? warningReport.name : (warningReport.enName || warningReport.name)) : ""
  onJmaKeyChanged: {
    warningReport = null
    nowcast = null
    Qt.callLater(refreshJma)
  }

  function refreshJma() {
    if (!jmaCovered) return
    if (!warningProc.running) {
      warningProc.command = ["python3", jmaHelper, "warnings", String(jmaPoint.latitude), String(jmaPoint.longitude)]
      warningProc.running = true
    }
    if (opened && !nowcastProc.running) {
      nowcastProc.command = ["python3", jmaHelper, "nowcast", String(jmaPoint.latitude), String(jmaPoint.longitude)]
      nowcastProc.running = true
    }
  }

  Process {
    id: warningProc
    stdout: StdioCollector {
      waitForEnd: true
      onStreamFinished: {
        try {
          var parsed = JSON.parse(String(text || ""))
          if (parsed.items) { root.warningReport = parsed; root.warningFailed = false }
          else if (parsed.outside) root.warningReport = null
          else root.warningFailed = true
        } catch (e) { root.warningFailed = true }
      }
    }
  }

  Process {
    id: nowcastProc
    stdout: StdioCollector {
      waitForEnd: true
      onStreamFinished: {
        try {
          var parsed = JSON.parse(String(text || ""))
          if (parsed.points) root.nowcast = parsed
        } catch (e) {}
      }
    }
  }

  // The nowcast updates every five minutes; follow it only while visible.
  Timer { interval: 300000; running: root.opened; repeat: true; onTriggered: root.refreshJma() }
  onOpenedChanged: if (opened) { refreshJma(); playEntrance() }

  // ---- Presentation: season, backdrop mode and the staggered entrance.
  // `sky` IPC can preview any backdrop; "auto" returns to weather and season.
  property string skyOverride: ""
  readonly property string skyMode: skyOverride || Japan.skyMode(current && current.openMeteoWeatherCode !== undefined ? current.openMeteoWeatherCode : NaN, clockNow)
  readonly property string conditionKanji: Japan.conditionKanji(current && current.openMeteoWeatherCode !== undefined ? current.openMeteoWeatherCode : NaN)
  property real entrance: 0
  property real tempTicker: 0
  // Sections fade and rise in one after another; `step` orders them.
  function stage(step) {
    if (!animations) return 1
    var t = Math.max(0, Math.min(1, (entrance - step * 0.07) / 0.35))
    return 1 - Math.pow(1 - t, 3)
  }
  NumberAnimation { id: entranceAnim; target: root; property: "entrance"; from: 0; to: 1; duration: 1100 }
  NumberAnimation { id: tempCount; target: root; property: "tempTicker"; duration: 900; easing.type: Easing.OutCubic }
  Timer { id: stampTimer; interval: 420; onTriggered: hanko.stamp() }
  function playEntrance() {
    if (!animations) { entrance = 1; hanko.stamp(); return }
    entranceAnim.restart()
    var t = parseFloat(reportTempNum)
    if (!isNaN(t)) { tempCount.from = t - 7; tempCount.to = t; tempCount.restart() }
    stampTimer.restart()
  }

  property string wttrLocation: ""

  // Configured location, read from the weather.json state file (owned by
  // omarchy-weather-location). The query is the wttr.in path segment
  // (coordinates when stored, else the encoded name); empty means IP
  // auto-detect. The watch makes hand edits take effect live.
  property var configuredLocationState: ({ name: "", latitude: null, longitude: null })
  readonly property string configuredLocation: configuredLocationState.name
  readonly property string locationQuery: Model.wttrLocationQuery(configuredLocationState.name, configuredLocationState.latitude, configuredLocationState.longitude)

  // Keep the previous report visible while the new location loads. The
  // editor remains open with a spinner, so stale data is never presented
  // under the newly configured location label.
  onLocationQueryChanged: {
    if (savingLocation) savingLocationQueryStarted = true
    forecastRetries = 0
    dailyForecastRetries = 0
    forecastProc.running = false
    dailyForecastProc.running = false
    Qt.callLater(refresh)
  }

  property FileView locationFile: FileView {
    path: Quickshell.env("HOME") + "/.local/state/omarchy/settings/weather.json"
    watchChanges: true
    printErrors: false
    onFileChanged: reload()
    onLoaded: root.configuredLocationState = Model.parseLocationFile(text())
    onLoadFailed: root.configuredLocationState = Model.parseLocationFile("")
  }

  // The first read can race shell startup (observed sporadically), leaving a
  // stored location unhonored until the next file write. One delayed reload
  // self-corrects; if the first read was fine it's a no-op, since identical
  // state doesn't change locationQuery and so triggers no refetch.
  Timer {
    interval: 1500
    running: true
    onTriggered: locationFile.reload()
  }

  property int forecastRetries: 0
  property int dailyForecastRetries: 0

  // Click-to-edit state for the location label.
  property bool editingLocation: false
  property bool savingLocation: false
  property bool savingLocationQueryStarted: false
  property var locationSuggestions: []
  property int suggestionIndex: 0
  property string geocodePendingQuery: ""
  property string geocodeActiveQuery: ""

  // Shared hero/bar icon state, updated with each successful weather response.
  property string label: ""

  // Prefer the same source for current conditions and the hourly forecast.
  // wttr remains a fallback while Open-Meteo is unavailable.
  readonly property bool hasConfiguredCoordinates: !isNaN(parseFloat(String(configuredLocationState.latitude))) && !isNaN(parseFloat(String(configuredLocationState.longitude)))
  readonly property var openMeteoCurrent: Model.openMeteoCurrentCondition(dailyForecastReport)
  readonly property var current: openMeteoCurrent || ((report && report.current_condition && report.current_condition[0]) ? report.current_condition[0] : null)
  readonly property var areaInfo: report && report.nearest_area && report.nearest_area[0] ? report.nearest_area[0] : null
  readonly property var forecastDays: Model.outlookDays(report, dailyForecastReport, todayLocal)
  readonly property string reportCountry: areaInfo && areaInfo.country && areaInfo.country[0] ? areaInfo.country[0].value : ""

  readonly property bool useImperial: Model.shouldUseImperial(setting("unit", ""), Qt.locale().name, reportCountry)

  // Auto-refresh interval in minutes; clamped to a sane minimum.
  readonly property int refreshMinutes: Math.max(1, parseInt(setting("refreshMinutes", 15), 10) || 15)

  readonly property string reportLocation:  configuredLocation || wttrLocation || (areaInfo && areaInfo.areaName && areaInfo.areaName[0] ? areaInfo.areaName[0].value : "")
  readonly property string reportTempNum:   current ? String(useImperial ? current.temp_F : current.temp_C) : ""
  readonly property string tempUnit:        "°" + (useImperial ? "F" : "C")
  readonly property string reportFeels:     current ? formatTemp(useImperial ? current.FeelsLikeF : current.FeelsLikeC) : ""
  // m/s in Japanese (as JMA reports it), km/h or mph in English.
  readonly property string reportWind:      current ? (lang === "ja" ? Model.windUnits(current.windspeedKmph, "ja", false).main : (useImperial ? (current.windspeedMiles + " mph") : (current.windspeedKmph + " km/h"))) : ""
  readonly property string reportHumidity:  current ? (current.humidity + "%") : ""

  function refresh() {
    // Each full refresh cycle gets a fresh retry budget, so an earlier
    // exhausted round (e.g. waking with the network still down) doesn't
    // starve retries for the rest of the session.
    forecastRetries = 0
    dailyForecastRetries = 0
    if (!forecastProc.running) forecastProc.running = true
    if (root.locationQuery === "" && !locationProc.running) locationProc.running = true
    // With stored coordinates this fetches open-meteo right away — no need
    // to wait for the slow wttr response. Without them it's a no-op until
    // wttr reports the detected area.
    refreshDailyForecast(null)
    refreshJma()
  }

  function refreshDailyForecast(sourceReport) {
    if (dailyForecastProc.running) return

    var lat = parseFloat(String(root.configuredLocationState.latitude))
    var lon = parseFloat(String(root.configuredLocationState.longitude))
    if (isNaN(lat) || isNaN(lon)) {
      var area = sourceReport && sourceReport.nearest_area && sourceReport.nearest_area[0] ? sourceReport.nearest_area[0] : root.areaInfo
      if (!area) return
      lat = parseFloat(String(area.latitude || ""))
      lon = parseFloat(String(area.longitude || ""))
    }
    if (isNaN(lat) || isNaN(lon)) return

    var url = "https://api.open-meteo.com/v1/forecast"
      + "?latitude=" + encodeURIComponent(String(lat))
      + "&longitude=" + encodeURIComponent(String(lon))
      + "&daily=weather_code,temperature_2m_max,temperature_2m_min,sunrise,sunset,uv_index_max,precipitation_probability_max,precipitation_sum,rain_sum,showers_sum,snowfall_sum,precipitation_hours,wind_speed_10m_max,wind_gusts_10m_max,wind_direction_10m_dominant"
      + "&current=temperature_2m,apparent_temperature,relative_humidity_2m,wind_speed_10m,wind_direction_10m,wind_gusts_10m,precipitation,weather_code,is_day"
      + "&hourly=temperature_2m,precipitation_probability,weather_code,is_day,wind_speed_10m,wind_direction_10m,wind_gusts_10m"
      + "&forecast_days=6"
      + "&timezone=auto"
    dailyForecastProc.command = Model.curlCommand(12, url)
    dailyForecastProc.running = true
  }

  // ---- Location editing. Clicking the location label swaps it for a search
  //      field; picking a geocoded suggestion persists name + coordinates to
  //      the module's shell.json entry. An empty commit returns to auto.
  function startEditingLocation() {
    editingLocation = true
    savingLocation = false
    savingLocationQueryStarted = false
    locationSuggestions = []
    suggestionIndex = 0
    Qt.callLater(function() {
      locationField.text = root.configuredLocation
      locationField.selectAll()
      locationField.forceActiveFocus()
    })
  }

  function cancelEditingLocation() {
    editingLocation = false
    savingLocation = false
    savingLocationQueryStarted = false
    locationSuggestions = []
    geocodeDebounce.stop()
    Qt.callLater(function() { if (keyCatcher) keyCatcher.forceActiveFocus() })
  }

  function commitLocation() {
    var location = Model.locationCommit(locationField.text, locationSuggestions, suggestionIndex)
    if (location.name === "") {
      clearLocation()
      return
    }
    savingLocation = true
    savingLocationQueryStarted = false
    configuredLocationState = {
      name: location.name,
      latitude: location.latitude,
      longitude: location.longitude
    }
    persistLocation(location.name, location.latitude, location.longitude)
  }

  function clearLocation() {
    persistLocation("", null, null)
    wttrLocation = ""
    cancelEditingLocation()
  }

  function pickSuggestion(suggestion) {
    if (!suggestion) return
    savingLocation = true
    savingLocationQueryStarted = false
    configuredLocationState = {
      name: suggestion.name,
      latitude: suggestion.latitude,
      longitude: suggestion.longitude
    }
    persistLocation(suggestion.name, suggestion.latitude, suggestion.longitude)
  }

  function finishSavingLocation() {
    if (savingLocation && savingLocationQueryStarted) cancelEditingLocation()
  }

  function persistLocation(name, latitude, longitude) {
    if (name && latitude !== null && longitude !== null)
      locationSaveProc.command = ["omarchy-weather-location", "--set", name, latitude + "," + longitude]
    else if (name)
      locationSaveProc.command = ["omarchy-weather-location", "--set", name]
    else
      locationSaveProc.command = ["omarchy-weather-location", "--clear"]
    locationSaveProc.running = true
  }

  // Debounced geocoding. Only one curl runs at a time; if the query moved on
  // while a fetch was in flight, the latest query is fetched right after.
  function requestGeocode() {
    var query = locationField.text.trim()
    if (query.length < 2) {
      locationSuggestions = []
      return
    }
    geocodePendingQuery = query
    if (!geocodeProc.running) startGeocode()
  }

  function startGeocode() {
    geocodeActiveQuery = geocodePendingQuery
    geocodeProc.command = Model.curlCommand(5, Model.geocodeUrl(geocodeActiveQuery, root.lang))
    geocodeProc.running = true
  }

  function buildForecastDays() {
    return Model.buildForecastDays(report, dailyForecastReport, root.todayLocal)
  }

  function openMeteoForecastDays() {
    return Model.openMeteoForecastDays(dailyForecastReport, root.todayLocal)
  }

  function wttrNextForecastDays() {
    return Model.wttrNextForecastDays(report, root.todayLocal)
  }

  function isFutureForecastDate(dateString) {
    return Model.isFutureForecastDate(dateString, root.todayLocal)
  }

  function roundedTemp(value) {
    return Model.roundedTemp(value)
  }

  function celsiusToFahrenheit(value) {
    return Model.celsiusToFahrenheit(value)
  }

  function formatTemp(value) {
    return Model.formatTemp(value, useImperial)
  }

  function dayName(dateString) {
    return Model.dayName(dateString, function(date) { return Qt.formatDate(date, "dddd") })
  }

  // Bare degree value (no unit letter), used in the forecast row.
  function bareTempForDay(day, kind) {
    return Model.bareTempForDay(day, kind, useImperial)
  }

  // Representative icon for a forecast day: the hourly entry nearest noon.
  function dayIcon(day) {
    return Model.dayIcon(day)
  }

  function iconForOpenMeteoCode(code) {
    return Model.iconForOpenMeteoCode(code)
  }

  // Mirrors omarchy-weather-icon's wttr.in code → nerd-font glyph mapping.
  function iconForCode(code, night) {
    return Model.iconForCode(code, night)
  }

  Process {
    id: forecastProc
    command: Model.curlCommand(10, "https://wttr.in/" + root.locationQuery + "?format=j1")
    stdout: StdioCollector {
      waitForEnd: true
      onStreamFinished: {
        var raw = String(text || "").trim()
        if (!raw) {
          root.scheduleForecastRetry()
          return
        }
        try {
          var parsed = JSON.parse(raw)
          root.report = parsed
          if (!root.hasConfiguredCoordinates)
            root.label = Model.provisionalCurrentIcon(parsed.current_condition && parsed.current_condition[0], root.label)
          root.forecastRetries = 0
          if (Model.weatherResponseCompletesSave(root.hasConfiguredCoordinates, "wttr"))
            root.finishSavingLocation()
          // Stored coordinates already drove the fast open-meteo fetch from
          // refresh(); only auto-detect needs the area wttr reported.
          if (isNaN(parseFloat(String(root.configuredLocationState.latitude))))
            root.refreshDailyForecast(parsed)
        } catch (e) {
          // Keep last-good report visible, but try again shortly.
          root.scheduleForecastRetry()
        }
      }
    }
  }

  // wttr.in can be slow or flaky, especially for a location it hasn't
  // cached yet. Retry a few times before leaving it to the refresh timer.
  function scheduleForecastRetry() {
    if (forecastRetries >= 3) return
    forecastRetries++
    forecastRetryTimer.restart()
  }

  Timer {
    id: forecastRetryTimer
    interval: 2500
    onTriggered: if (!forecastProc.running) forecastProc.running = true
  }

  // With configured coordinates this fetch is the only thing that updates the
  // bar icon, so a dropped response (e.g. waking before the network is back)
  // must retry rather than wait out the refresh timer with a stale icon.
  function scheduleDailyForecastRetry() {
    if (dailyForecastRetries >= 3) return
    dailyForecastRetries++
    dailyForecastRetryTimer.restart()
  }

  Timer {
    id: dailyForecastRetryTimer
    interval: 2500
    onTriggered: root.refreshDailyForecast(null)
  }

  Process {
    id: dailyForecastProc
    stdout: StdioCollector {
      waitForEnd: true
      onStreamFinished: {
        var raw = String(text || "").trim()
        if (!raw) {
          root.scheduleDailyForecastRetry()
          return
        }
        try {
          var parsed = JSON.parse(raw)
          var parsedCurrent = Model.openMeteoCurrentCondition(parsed)
          if (!parsedCurrent || !parsed.daily || !parsed.hourly) { root.scheduleDailyForecastRetry(); return }
          root.dailyForecastReport = parsed
          root.updatedAt = Date.now()
          root.clockNow = Date.now()
          root.label = Model.currentIcon(parsedCurrent, root.label)
          root.dailyForecastRetries = 0
          if (Model.weatherResponseCompletesSave(root.hasConfiguredCoordinates, "open-meteo"))
            root.finishSavingLocation()
        } catch (e) {
          // Keep last-good daily forecast visible, but try again shortly.
          root.scheduleDailyForecastRetry()
        }
      }
    }
  }

  Process {
    id: geocodeProc
    stdout: StdioCollector {
      waitForEnd: true
      onStreamFinished: {
        root.locationSuggestions = !root.editingLocation ? []
          : Model.isJapaneseText(root.geocodeActiveQuery) ? Model.parseGsiResults(text) : Model.parseGeocodingResults(text)
        root.suggestionIndex = 0
        if (root.geocodePendingQuery !== root.geocodeActiveQuery) Qt.callLater(root.startGeocode)
      }
    }
  }

  Timer {
    id: geocodeDebounce
    interval: 300
    onTriggered: root.requestGeocode()
  }

  Process {
    id: locationSaveProc
    onExited: function(exitCode) {
      if (exitCode !== 0 || !root.savingLocation) return

      // FileView handles changed locations. Explicitly refresh here too so
      // saving the already-active location cannot strand the spinner.
      locationFile.reload()
      if (!root.savingLocationQueryStarted) {
        root.savingLocationQueryStarted = true
        root.forecastRetries = 0
        root.dailyForecastRetries = 0
        forecastProc.running = false
        dailyForecastProc.running = false
        Qt.callLater(root.refresh)
      }
    }
  }

  Process {
    id: locationProc
    command: Model.curlCommand(4, "https://wttr.in/?format=%l")
    stdout: StdioCollector {
      waitForEnd: true
      onStreamFinished: {
        var raw = String(text || "").trim()
        if (!raw) return
        root.wttrLocation = raw.split(",")[0]
      }
    }
  }

  Timer {
    id: refreshTimer
    interval: root.refreshMinutes * 60 * 1000
    running: true
    repeat: true
    triggeredOnStart: true
    onTriggered: root.refresh()
  }

  IpcHandler {
    target: root.ipcTarget

    function open(): void { root.openFromHotkey() }
    function close(): void { root.close() }
    function show(): void { root.openFromHotkey() }
    function hide(): void { root.close() }
    function toggle(): void { root.toggle() }
    function detail(section: string): void {
      root.openFromHotkey()
      weatherDetails.toggleDetail(section)
    }
    function edit(): void { root.openFromHotkey(); root.startEditingLocation() }
    // Radar controls for the rain card: play, pause, zoomin, zoomout, live.
    function radar(action: string): void { weatherDetails.radarControl(action) }
    function language(code: string): void { root.setLanguage(code) }
    function animations(state: string): void { root.setAnimations(state !== "off") }
    function sky(mode: string): void {
      root.skyOverride = ["sakura", "fireflies", "momiji", "yuki", "snow", "rain", "thunder", "fog"].indexOf(mode) >= 0 ? mode : ""
    }
  }

  KeyboardPanel {
    id: panel
    anchorItem: root.anchorItem
    owner: root.barIdentity
    bar: root.bar
    open: root.opened
    centerOnBar: true
    focusTarget: keyCatcher
    contentWidth: panel.fittedContentWidth(Style.space(640))
    contentHeight: panel.fittedContentHeight(weatherColumn.implicitHeight)

    PanelKeyCatcher {
      id: keyCatcher
      anchors.fill: parent
      blocked: root.editingLocation
      onReturnRequested: root.startEditingLocation()
      onCloseRequested: root.close()
      onTabRequested: function(direction) { root.switchPanel(direction) }

      Flickable {
        id: weatherScroll
        anchors.fill: parent
        contentWidth: width
        contentHeight: weatherColumn.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height

        SeasonalSky {
          x: Style.space(4)
          width: weatherColumn.width - Style.space(8)
          height: conditionLine.y + conditionLine.height + Style.space(10)
          mode: root.skyMode
          running: root.opened && root.animations
          ink: root.bar.foreground
          accent: Color.accent
          opacity: root.stage(0)
        }

        Column {
          id: weatherColumn
          width: weatherScroll.width
          spacing: Style.space(18)
          opacity: root.opened ? 1 : 0
          Behavior on opacity { enabled: root.animations; NumberAnimation { duration: 240; easing.type: Easing.OutCubic } }

      // ---- Header: title and the 日本語 / English switch.
      Item {
        width: parent.width
        height: languageSwitch.implicitHeight
        opacity: root.stage(0)

        // 二十四節気 · 七十二候 — the current solar term and micro-season.
        Text {
          anchors.left: parent.left
          anchors.leftMargin: Style.space(16)
          anchors.verticalCenter: parent.verticalCenter
          width: parent.width - languageSwitch.width - motionSwitch.width - Style.space(60)
          elide: Text.ElideRight
          textFormat: Text.PlainText
          text: Japan.seasonLabel(root.clockNow, root.lang)
          color: Qt.alpha(root.bar.foreground, 0.55)
          font.family: root.bar.fontFamily
          font.pixelSize: Style.font.caption
          font.letterSpacing: 1.5
        }

        // Animations on/off. Wrapped so it also works from the keyboard.
        Row {
          id: motionSwitch
          anchors.right: languageSwitch.left
          anchors.rightMargin: Style.space(12)
          anchors.verticalCenter: parent.verticalCenter
          spacing: Style.space(2)
          activeFocusOnTab: true
          Accessible.role: Accessible.CheckBox
          Accessible.name: root.tr("Animații", "アニメーション")
          Accessible.checked: root.animations
          Accessible.onToggleAction: root.setAnimations(!root.animations)
          Keys.onReturnPressed: root.setAnimations(!root.animations)
          Keys.onSpacePressed: root.setAnimations(!root.animations)

          Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.tr("Mișcare", "動き")
            color: Qt.alpha(root.bar.foreground, motionToggle.containsMouse || motionSwitch.activeFocus ? 0.9 : 0.55)
            font.family: root.bar.fontFamily
            font.pixelSize: Style.font.caption
            TapHandler { onTapped: root.setAnimations(!root.animations) }
          }
          ToggleSwitch {
            id: motionToggle
            anchors.verticalCenter: parent.verticalCenter
            checked: root.animations
            hasCursor: motionSwitch.activeFocus
            foreground: root.bar.foreground
            onToggled: root.setAnimations(!root.animations)
          }
        }

        ButtonGroup {
          id: languageSwitch
          anchors.right: parent.right
          anchors.rightMargin: Style.space(16)
          spacing: Style.space(4)
          options: [{ value: "ja", label: "日本語" }, { value: "en", label: "Română" }]
          value: root.lang
          foreground: root.bar.foreground
          fontFamily: root.bar.fontFamily
          fontSize: Style.font.bodySmall
          Accessible.name: "Language / 言語"
          onChanged: function(value) { root.setLanguage(value) }
        }
      }

      // ---- Hero row: big icon + temp on the left; location and stats stacked on the right.
      Item {
        width: parent.width
        opacity: root.stage(1)
        transform: Translate { y: (1 - root.stage(1)) * Style.space(14) }
        height: Math.max(heroLeft.height, heroRight.height)

        Row {
          id: heroLeft
          anchors.left: parent.left
          anchors.leftMargin: Style.space(16)
          anchors.verticalCenter: parent.verticalCenter
          spacing: Style.space(16)

          Text {
            id: heroIcon
            textFormat: Text.PlainText
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: 5
            text: root.label || "—"
            font.family: root.bar.fontFamily
            // Decorative condition emoji; intentionally larger than the
            // Style.font.* scale's displayLarge (28).
            font.pixelSize: 64
            color: Color.accent
            SequentialAnimation on anchors.verticalCenterOffset {
              running: root.opened && root.animations
              loops: Animation.Infinite
              NumberAnimation { from: 3; to: -2; duration: 2400; easing.type: Easing.InOutSine }
              NumberAnimation { from: -2; to: 3; duration: 2400; easing.type: Easing.InOutSine }
            }
          }

          Row {
            anchors.verticalCenter: parent.verticalCenter
            spacing: Style.space(2)

            Text {
              id: tempBig
              textFormat: Text.PlainText
              text: tempCount.running ? String(Math.round(root.tempTicker)) : (root.reportTempNum || "—")
              color: root.bar.foreground
              font.family: root.bar.fontFamily
              // Hero temperature read-out; deliberately oversized, outside
              // the Style.font.* scale.
              font.pixelSize: 56
              font.bold: true
            }
            Text {
              textFormat: Text.PlainText
              text: root.current ? root.tempUnit : ""
              color: root.bar.foreground
              font.family: root.bar.fontFamily
              font.pixelSize: Style.font.display
              anchors.top: tempBig.top
              anchors.topMargin: Style.space(10)
            }
          }

          Hanko {
            id: hanko
            anchors.verticalCenter: parent.verticalCenter
            size: Style.space(44)
            kanji: root.conditionKanji
            animated: root.animations
            caption: root.lang === "en" ? Japan.sealCaption(root.conditionKanji) : ""
            captionColor: root.bar.foreground
            captionFont: root.bar.fontFamily
            Accessible.role: Accessible.Graphic
            Accessible.name: root.conditionKanji + " " + Japan.sealCaption(root.conditionKanji)
          }
        }

        Column {
          id: heroRight
          width: weatherStats.implicitWidth
          anchors.right: parent.right
          anchors.rightMargin: Style.space(20)
          anchors.verticalCenter: parent.verticalCenter
          spacing: Style.space(12)

          Row {
            visible: !root.editingLocation && root.reportLocation !== ""
            spacing: Style.space(6)

            TapHandler {
              onTapped: root.startEditingLocation()
            }
            HoverHandler {
              cursorShape: Qt.PointingHandCursor
            }

            Text {
              text: ""  // nf-fa-map_marker
              color: Qt.darker(root.bar.foreground, 1.4)
              font.family: root.bar.fontFamily
              font.pixelSize: Style.font.body
              anchors.verticalCenter: parent.verticalCenter
            }
            Text {
              textFormat: Text.PlainText
              text: (root.reportLocation || "").toUpperCase()
              color: Qt.darker(root.bar.foreground, 1.4)
              font.family: root.bar.fontFamily
              font.pixelSize: Style.font.body
              font.letterSpacing: 1
              anchors.verticalCenter: parent.verticalCenter
            }
          }

          Row {
            visible: root.editingLocation
            spacing: Style.space(6)

            TextField {
              id: locationField
              width: Style.space(190)
              enabled: !root.savingLocation
              placeholderText: root.tr("Găsește oraș japonez", "市区町村を検索")
              foreground: root.bar.foreground
              font.family: root.bar.fontFamily

              onTextChanged: if (root.editingLocation && !root.savingLocation) geocodeDebounce.restart()

              Keys.onPressed: function(event) {
                if (event.key === Qt.Key_Escape) {
                  root.cancelEditingLocation()
                  event.accepted = true
                } else if (event.key === Qt.Key_Down) {
                  if (root.suggestionIndex < root.locationSuggestions.length - 1) root.suggestionIndex++
                  event.accepted = true
                } else if (event.key === Qt.Key_Up) {
                  if (root.suggestionIndex > 0) root.suggestionIndex--
                  event.accepted = true
                } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                  root.commitLocation()
                  event.accepted = true
                }
              }
            }

            // Clear back to IP auto-detect. While a committed location is
            // loading, this same compact affordance becomes a spinner.
            Rectangle {
              width: Style.space(18)
              height: Style.space(18)
              anchors.verticalCenter: parent.verticalCenter
              radius: Math.min(4, Style.cornerRadius)
              color: !root.savingLocation && clearLocationArea.containsMouse ? Style.hoverFillFor(root.bar.foreground, Color.accent) : "transparent"

              Text {
                textFormat: Text.PlainText
                anchors.centerIn: parent
                text: root.savingLocation ? "󰦖" : "✕"
                font.family: root.bar.fontFamily
                color: Qt.darker(root.bar.foreground, 1.4)
                font.pixelSize: Style.font.bodySmall

                RotationAnimator on rotation {
                  running: root.savingLocation
                  from: 0; to: 360
                  duration: 800
                  loops: Animation.Infinite
                }
              }

              MouseArea {
                id: clearLocationArea
                anchors.fill: parent
                enabled: !root.savingLocation
                hoverEnabled: true
                cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: root.clearLocation()
              }
            }
          }

          Row {
            id: weatherStats
            visible: !!root.current
            spacing: Style.space(36)

            Column {
              spacing: Style.space(5)
              Text {
                text: root.tr("RESIMȚIT", "体感")
                color: Qt.darker(root.bar.foreground, 1.5)
                font.family: root.bar.fontFamily
                font.pixelSize: Style.font.bodySmall
                font.letterSpacing: 1
              }
              Text {
                textFormat: Text.PlainText
                text: root.reportFeels
                color: root.bar.foreground
                font.family: root.bar.fontFamily
                font.pixelSize: Style.font.title
              }
            }

            Column {
              spacing: Style.space(5)
              Text {
                text: root.tr("VÂNT", "風")
                color: Qt.darker(root.bar.foreground, 1.5)
                font.family: root.bar.fontFamily
                font.pixelSize: Style.font.bodySmall
                font.letterSpacing: 1
              }
              Text {
                textFormat: Text.PlainText
                text: root.reportWind
                color: root.bar.foreground
                font.family: root.bar.fontFamily
                font.pixelSize: Style.font.title
              }
            }

            Column {
              spacing: Style.space(5)
              Text {
                text: root.tr("UMID.", "湿度")
                color: Qt.darker(root.bar.foreground, 1.5)
                font.family: root.bar.fontFamily
                font.pixelSize: Style.font.bodySmall
                font.letterSpacing: 1
              }
              Text {
                textFormat: Text.PlainText
                text: root.reportHumidity
                color: root.bar.foreground
                font.family: root.bar.fontFamily
                font.pixelSize: Style.font.title
              }
            }
          }
        }
      }

      Text {
        id: conditionLine
        opacity: root.stage(2)
        text: Model.conditionName(root.current, root.lang) + "  ·  " + (root.current && Number(root.current.isDay) === 0 ? root.tr("LA NOAPTE", "今夜") : root.tr("CONDIȚII CURENTE", "現在の天気"))
        color: Qt.alpha(root.bar.foreground, 0.65)
        font.family: root.bar.fontFamily
        font.pixelSize: Style.font.bodySmall
        font.letterSpacing: 1
      }

      // ---- JMA warnings and advisories for the municipality (気象警報・注意報).
      Rectangle {
        id: warningCard
        opacity: root.stage(3)
        transform: Translate { y: (1 - root.stage(3)) * Style.space(14) }
        readonly property var items: root.warningReport && root.warningReport.items ? root.warningReport.items : []
        readonly property var colors: Model.warningColors(items.length ? items[0].severity : "")
        visible: root.jmaCovered && (root.warningReport !== null || root.warningFailed)
        width: parent.width
        implicitHeight: warningColumn.implicitHeight + Style.space(items.length ? 24 : 16)
        height: implicitHeight
        radius: Style.space(8)
        color: items.length ? Qt.alpha(colors.border, 0.12) : "transparent"
        border.width: items.length ? 1 : 0
        border.color: Qt.alpha(colors.border, 0.7)

        Column {
          id: warningColumn
          x: Style.space(12); y: Style.space(warningCard.items.length ? 12 : 8)
          width: parent.width - Style.space(24)
          spacing: Style.space(8)

          Item {
            width: parent.width
            height: warningTitle.implicitHeight

            Text {
              id: warningTitle
              width: parent.width - warningLink.implicitWidth - Style.space(12)
              elide: Text.ElideRight
              textFormat: Text.PlainText
              text: root.warningReport
                ? (warningCard.items.length
                    ? root.tr("AVERTIZĂRI & ALERTE", "気象警報・注意報") + "  ·  " + root.warningAreaName
                      + (root.warningReport.reportedAt ? "  ·  " + root.tr("emis ", "発表 ") + String(root.warningReport.reportedAt).slice(11, 16) : "")
                    : "✓  " + root.tr("Nicio avertizare activă", "発表中の警報・注意報はありません") + "  ·  " + root.warningAreaName)
                  + (root.warningFailed ? root.tr("  ·  actualizare eșuată", "  ·  更新に失敗") : "")
                : root.tr("Avertizări indisponibile · se reîncearcă la următoarea actualizare", "警報・注意報を取得できません · 次回更新時に再試行")
              color: warningCard.items.length ? root.bar.foreground : Qt.alpha(root.bar.foreground, 0.6)
              font.family: root.bar.fontFamily
              font.pixelSize: warningCard.items.length ? Style.font.bodySmall : Style.font.caption
              font.bold: warningCard.items.length > 0
              font.letterSpacing: warningCard.items.length ? 1 : 0
            }
            Text {
              id: warningLink
              anchors.right: parent.right
              visible: !!root.warningReport
              text: root.tr("JMA ↗", "気象庁 ↗")
              color: Color.accent
              font.family: root.bar.fontFamily
              font.pixelSize: Style.font.caption
              TapHandler {
                onTapped: Qt.openUrlExternally("https://www.jma.go.jp/bosai/warning/#area_type=class20s&area_code="
                  + root.warningReport.areaCode + "&lang=" + root.lang)
              }
              HoverHandler { cursorShape: Qt.PointingHandCursor }
            }
          }

          Flow {
            visible: warningCard.items.length > 0
            width: parent.width
            spacing: Style.space(6)
            Repeater {
              model: warningCard.items
              Rectangle {
                required property var modelData
                readonly property var colors: Model.warningColors(modelData.severity)
                width: chipText.implicitWidth + Style.space(16)
                height: chipText.implicitHeight + Style.space(8)
                radius: Style.space(4)
                color: colors.fill
                border.width: 1
                border.color: colors.border
                // Warnings (レベル3+) pulse a ring so they read as urgent.
                Rectangle {
                  id: pulseRing
                  property real pulse: 0
                  anchors.centerIn: parent
                  width: parent.width; height: parent.height; radius: parent.radius
                  visible: modelData.level >= 30
                  color: "transparent"; border.width: 2; border.color: parent.colors.border
                  scale: 1 + pulse * 0.22; opacity: (1 - pulse) * 0.8
                  NumberAnimation on pulse { from: 0; to: 1; duration: 1600; loops: Animation.Infinite; running: root.opened && root.animations && pulseRing.visible }
                }
                Text {
                  id: chipText
                  anchors.centerIn: parent
                  textFormat: Text.PlainText
                  text: Model.warningLabel(modelData, root.lang)
                  color: parent.colors.text
                  font.family: root.bar.fontFamily
                  font.pixelSize: Style.font.caption
                  font.bold: modelData.level >= 30
                }
              }
            }
          }

          // JMA headlines are published in Japanese only.
          Text {
            visible: root.lang === "ja" && !!root.warningReport && root.warningReport.headline !== ""
            width: parent.width
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: root.warningReport ? root.warningReport.headline : ""
            color: Qt.alpha(root.bar.foreground, 0.8)
            font.family: root.bar.fontFamily
            font.pixelSize: Style.font.caption
          }
        }
      }

      Text {
        visible: !!root.jmaPoint && !root.jmaCovered
        opacity: root.stage(3)
        width: parent.width
        wrapMode: Text.Wrap
        text: root.tr("Radarul, prognoza de ploaie și alertele JMA acoperă doar locații din Japonia. Apasă pe locație pentru a alege un oraș japonez.",
                      "雨雲レーダー・降水ナウキャスト・気象警報は日本国内のみ対応しています。地名をクリックして国内の市区町村を選んでください。")
        color: Qt.alpha(root.bar.foreground, 0.6)
        font.family: root.bar.fontFamily
        font.pixelSize: Style.font.caption
      }

      Rectangle {
        width: parent.width
        opacity: root.stage(4)
        transform: Translate { y: (1 - root.stage(4)) * Style.space(14) }
        implicitHeight: outingText.implicitHeight + Style.space(24)
        height: implicitHeight
        radius: Style.space(8)
        color: Qt.alpha(Color.accent, 0.08)
        Text {
          id: outingText
          x: Style.space(12); y: Style.space(12)
          width: parent.width - Style.space(24)
          text: root.tr("LA PLECARE", "おでかけ") + "  ·  " + [Model.nowcastSummary(root.jmaCovered ? root.nowcast : null, root.clockNow, root.lang),
            Model.headingOut(root.dailyForecastReport, root.clockNow, root.updatedAt > 0 && root.clockNow - root.updatedAt > root.refreshMinutes * 120000, root.lang)].filter(function(part) { return part !== "" }).join(" ")
          textFormat: Text.PlainText
          wrapMode: Text.Wrap
          color: root.bar.foreground
          font.family: root.bar.fontFamily
          font.pixelSize: Style.font.bodySmall
        }
      }

      // ---- Geocoding suggestions while the location is being edited.
      Column {
        visible: root.editingLocation && !root.savingLocation && root.locationSuggestions.length > 0
        width: parent.width
        spacing: 0

        Repeater {
          model: root.locationSuggestions

          Rectangle {
            required property var modelData
            required property int index
            width: parent.width
            height: suggestionRow.implicitHeight + Style.space(12)
            radius: Style.cornerRadius
            color: index === root.suggestionIndex ? Style.hoverFillFor(root.bar.foreground, Color.accent) : "transparent"

            Row {
              id: suggestionRow
              anchors.left: parent.left
              anchors.leftMargin: Style.space(16)
              anchors.verticalCenter: parent.verticalCenter
              spacing: Style.space(8)

              Text {
                textFormat: Text.PlainText
                text: modelData.name
                color: index === root.suggestionIndex ? Style.hoverStateColor(root.bar.foreground, Color.accent) : root.bar.foreground
                font.family: root.bar.fontFamily
                font.pixelSize: Style.font.body
              }
              Text {
                textFormat: Text.PlainText
                visible: text !== ""
                text: modelData.description
                color: Qt.darker(root.bar.foreground, 1.5)
                font.family: root.bar.fontFamily
                font.pixelSize: Style.font.bodySmall
                anchors.verticalCenter: parent.verticalCenter
              }
            }

            MouseArea {
              anchors.fill: parent
              hoverEnabled: true
              cursorShape: Qt.PointingHandCursor
              onPositionChanged: root.suggestionIndex = index
              onClicked: root.pickSuggestion(modelData)
            }
          }
        }
      }

      Text {
        visible: !root.current
        text: root.tr("Se încarcă prognoza…", "予報を取得中…")
        color: Qt.darker(root.bar.foreground, 1.5)
        font.family: root.bar.fontFamily
        font.pixelSize: Style.font.bodySmall
        font.italic: true
      }

      WeatherDetails {
        id: weatherDetails
        width: parent.width
        opacity: root.stage(5)
        transform: Translate { y: (1 - root.stage(5)) * Style.space(14) }
        weather: root
        bar: root.bar
      }

      // ---- Divider between current conditions and forecast.
      Rectangle {
        visible: root.forecastDays.length > 0
        width: parent.width * root.stage(6)
        height: Style.spacing.hairline
        color: root.bar.foreground
        opacity: 0.12
      }

      // ---- Outlook: today (highlighted) and the next five days as tiles.
      Row {
        id: forecastRow
        visible: root.forecastDays.length > 0
        width: parent.width

        Repeater {
          model: root.forecastDays

          Item {
            id: dayTile
            required property var modelData
            required property int index
            width: forecastRow.width / Math.max(1, root.forecastDays.length)
            height: dayColumn.implicitHeight + Style.space(20)
            opacity: root.stage(7 + index * 0.6)
            transform: Translate { y: (1 - root.stage(7 + index * 0.6)) * Style.space(10) }

            // Today's card, with a slow breathing border while the popup is open.
            Rectangle {
              visible: dayTile.modelData.isToday
              anchors.fill: parent
              anchors.margins: Style.space(3)
              radius: Style.space(10)
              color: Qt.alpha(Color.accent, 0.12)
              border.width: 1
              border.color: Qt.alpha(Color.accent, 0.35 + breath * 0.4)
              property real breath: 0.5
              SequentialAnimation on breath {
                running: root.opened && root.animations && dayTile.modelData.isToday
                loops: Animation.Infinite
                NumberAnimation { from: 0; to: 1; duration: 1800; easing.type: Easing.InOutSine }
                NumberAnimation { from: 1; to: 0; duration: 1800; easing.type: Easing.InOutSine }
              }
            }

            Column {
              id: dayColumn
              anchors.centerIn: parent
              spacing: Style.space(4)

              Text {
                anchors.horizontalCenter: parent.horizontalCenter
                textFormat: Text.PlainText
                text: dayTile.modelData.isToday ? root.tr("AZI", "今日") : Model.dayShort(dayTile.modelData.date, root.lang)
                color: dayTile.modelData.isToday ? Color.accent : Qt.darker(root.bar.foreground, 1.4)
                font.family: root.bar.fontFamily
                font.pixelSize: Style.font.caption
                font.letterSpacing: 1
                font.bold: dayTile.modelData.isToday
              }
              Text {
                anchors.horizontalCenter: parent.horizontalCenter
                textFormat: Text.PlainText
                text: root.dayIcon(dayTile.modelData)
                color: dayTile.modelData.isToday ? Color.accent : root.bar.foreground
                font.family: root.bar.fontFamily
                font.pixelSize: Style.font.display
              }
              Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Style.space(6)
                Text {
                  textFormat: Text.PlainText
                  text: root.bareTempForDay(dayTile.modelData, "max")
                  color: root.bar.foreground
                  font.family: root.bar.fontFamily
                  font.pixelSize: Style.font.body
                  font.bold: dayTile.modelData.isToday
                }
                Text {
                  textFormat: Text.PlainText
                  text: root.bareTempForDay(dayTile.modelData, "min")
                  color: Qt.darker(root.bar.foreground, 1.5)
                  font.family: root.bar.fontFamily
                  font.pixelSize: Style.font.body
                }
              }
              Text {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: dayTile.modelData.rain !== null && dayTile.modelData.rain !== undefined
                textFormat: Text.PlainText
                text: root.tr("ploaie ", "雨 ") + Math.round(dayTile.modelData.rain || 0) + "%"
                color: (dayTile.modelData.rain || 0) >= 50 ? Color.accent : Qt.alpha(root.bar.foreground, 0.5)
                font.family: root.bar.fontFamily
                font.pixelSize: Style.font.caption
              }
            }
          }
        }
      }
      Text {
        width: parent.width
        wrapMode: Text.Wrap
        opacity: root.stage(9)
        text: root.tr("Open-Meteo / wttr.in · Radar & alerte: JMA · Ora Japoniei (JST) · Clic-mijloc pe bară pentru actualizare",
                     "Open-Meteo / wttr.in · レーダー・警報: 気象庁 · 時刻は日本時間 · バーを中クリックで更新")
        color: Qt.alpha(root.bar.foreground, 0.45)
        font.family: root.bar.fontFamily
        font.pixelSize: Style.font.caption
      }

      // 青海波 wave band closing the panel.
      Seigaiha {
        width: parent.width
        height: Style.space(34)
        color: Color.accent
        running: root.opened && root.animations
        opacity: 0.6 * root.stage(9)
      }
    }
  }
  }
  }

}
