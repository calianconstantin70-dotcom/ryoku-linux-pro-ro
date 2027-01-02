import QtQuick
import QtQuick.Controls
import Quickshell
import Quickshell.Io
import qs.Commons
import qs.Commons as Commons
import qs.Ui

Panel {
  id: root
  moduleName: "maen.omaopus"
  ipcTarget: "maen.omaopus"
  manageIpc: false

  readonly property color foreground: bar ? bar.foreground : Commons.Color.foreground
  readonly property color dim: Qt.darker(foreground, 1.45)
  readonly property color muted: Qt.darker(foreground, 1.85)
  readonly property color accent: Commons.Color.accent
  readonly property string fontFamily: bar ? bar.fontFamily : Style.font.family
  readonly property string backendPath: Qt.resolvedUrl("oma-player").toString().replace(/^file:\/\//, "")
  readonly property string statusPath: (Quickshell.env("XDG_STATE_HOME") || (Quickshell.env("HOME") + "/.local/state")) + "/omaopus/status.json"
  readonly property string prefsPath: (Quickshell.env("XDG_STATE_HOME") || (Quickshell.env("HOME") + "/.local/state")) + "/omaopus/preferences.json"

  // Player State
  property bool isPlaying: false
  property bool isPaused: false
  property bool isBusy: false
  property string currentTitle: ""
  property string currentArtist: ""
  property string currentUrl: ""
  property int currentPositionSec: 0
  property int totalDurationSec: 0
  property int volume: 70
  property bool currentTrackIsOffline: false

  // User Preferences
  property string activeTab: "search"
  property bool soundEnabled: true
  property bool autoPlayQueue: true
  property bool visualizerEnabled: true
  property int cosmicTheme: 0

  // Search State
  property var searchResults: []
  property bool isSearching: false
  property string lastQuery: ""

  // Queue State
  property var queueTracks: []
  property int queueIndex: -1

  // Favorites State
  property var favorites: []

  // Playlists State
  property var playlists: []
  property var selectedPlaylist: null
  property bool isInPlaylistDetail: false
  property bool showNewPlaylistInput: false

  // Downloads State
  property var downloads: []
  property var downloadingMap: ({})
  property var downloadedMap: ({})
  property bool isDownloading: false

  // Add to Playlist Modal State
  property bool showAddToPlaylistModal: false
  property var trackToAddToPlaylist: null

  function playSound(name) {
    if (!soundEnabled) return
    soundProc.command = [root.backendPath, "sound", name]
    soundProc.running = true
  }

  function refreshStatus() {
    if (statusProc.running) return
    statusProc.running = true
  }

  function refreshQueue() {
    if (queueProc.running) return
    queueProc.running = true
  }

  function refreshFavorites() {
    if (favProc.running) return
    favProc.running = true
  }

  function refreshPrefs() {
    if (prefsProc.running) return
    prefsProc.running = true
  }

  function refreshPlaylists() {
    if (playlistListProc.running) return
    playlistListProc.running = true
  }

  function openPlaylist(item) {
    if (!item || !item.id) return
    playlistGetProc.targetId = item.id
    playlistGetProc.running = true
  }

  function closePlaylistDetail() {
    isInPlaylistDetail = false
    selectedPlaylist = null
  }

  function createPlaylist(name) {
    var trimmed = (name || "").trim()
    if (!trimmed) return
    playlistActionProc.command = [root.backendPath, "playlist-create", trimmed]
    playlistActionProc.running = true
    showNewPlaylistInput = false
  }

  function deletePlaylist(item) {
    if (!item || !item.id) return
    playlistActionProc.command = [root.backendPath, "playlist-delete", item.id]
    playlistActionProc.running = true
    if (selectedPlaylist && selectedPlaylist.id === item.id) {
      closePlaylistDetail()
    }
  }

  function addTrackToPlaylist(plId, track) {
    if (!plId || !track) return
    playlistActionProc.command = [root.backendPath, "playlist-add-track", plId, JSON.stringify(track)]
    playlistActionProc.running = true
    showAddToPlaylistModal = false
    trackToAddToPlaylist = null
  }

  function removeTrackFromPlaylist(plId, trackKey) {
    if (!plId || !trackKey) return
    playlistActionProc.command = [root.backendPath, "playlist-remove-track", plId, trackKey]
    playlistActionProc.running = true
  }

  function promptAddToPlaylist(track) {
    if (!track) return
    trackToAddToPlaylist = track
    showAddToPlaylistModal = true
    refreshPlaylists()
  }

  function refreshDownloads() {
    if (downloadListProc.running) return
    downloadListProc.running = true
  }

  function downloadTrack(item) {
    if (!item) return
    var trackObj = {
      id: item.id || (item.url ? (item.url.match(/v=([a-zA-Z0-9_-]+)/) || [])[1] : "") || item.url,
      title: item.title || "Unknown Track",
      artist: item.artist || "Unknown Artist",
      url: item.url || item.path || "",
      duration: item.duration || ""
    }
    var ing = Object.assign({}, root.downloadingMap)
    ing[trackObj.id] = { title: trackObj.title, artist: trackObj.artist }
    root.downloadingMap = ing
    root.isDownloading = true

    downloadActionProc.command = [root.backendPath, "download-track", JSON.stringify(trackObj)]
    downloadActionProc.running = true
    root.playSound("click")
  }

  function deleteDownload(id) {
    if (!id) return
    downloadActionProc.command = [root.backendPath, "download-delete", id]
    downloadActionProc.running = true
  }

  function isTrackDownloaded(item) {
    if (!item) return false
    var key1 = item.id || ""
    var key2 = item.url || ""
    return !!(root.downloadedMap[key1] || (key2 && root.downloadedMap[key2]))
  }

  function isTrackDownloading(item) {
    if (!item) return false
    var key1 = item.id || ""
    var key2 = item.url || ""
    return !!(root.downloadingMap[key1] || (key2 && root.downloadingMap[key2]))
  }

  function isCurrentTrackDownloaded() {
    return root.currentTrackIsOffline || isTrackDownloaded({ id: root.currentUrl, url: root.currentUrl })
  }

  function isCurrentTrackDownloading() {
    return isTrackDownloading({ id: root.currentUrl, url: root.currentUrl })
  }

  function downloadCurrentTrack() {
    if (!root.currentUrl) return
    downloadTrack({
      id: root.currentUrl,
      title: root.currentTitle,
      artist: root.currentArtist,
      url: root.currentUrl,
      duration: root.formatTime(root.totalDurationSec)
    })
  }

  function playPlaylist(pl, startIndex, shuffle) {
    if (!pl || !pl.tracks || pl.tracks.length === 0) return
    var tracks = pl.tracks.slice()
    if (shuffle) {
      for (var i = tracks.length - 1; i > 0; i--) {
        var j = Math.floor(Math.random() * (i + 1))
        var temp = tracks[i]
        tracks[i] = tracks[j]
        tracks[j] = temp
      }
      root.playTrack(tracks[0])
      var rest = tracks.slice(1)
      root.setQueue(rest)
    } else {
      var idx = startIndex || 0
      if (idx < 0 || idx >= tracks.length) idx = 0
      root.playTrack(tracks[idx])
      var newQueue = []
      for (var k = idx + 1; k < tracks.length; k++) {
        newQueue.push(tracks[k])
      }
      for (var m = 0; m < idx; m++) {
        newQueue.push(tracks[m])
      }
      root.setQueue(newQueue)
    }
  }

  function playAllOffline(shuffle) {
    if (!downloads || downloads.length === 0) return
    var pl = { tracks: downloads }
    playPlaylist(pl, 0, shuffle)
  }

  function togglePlayPause() {
    isBusy = true
    execAction("toggle")
  }

  function nextTrack() {
    isBusy = true
    execAction("next")
  }

  function prevTrack() {
    isBusy = true
    execAction("prev")
  }

  function playTrack(item) {
    if (!item || !item.url) return
    isBusy = true
    currentTitle = item.title || "Loading..."
    currentArtist = item.artist || ""
    currentUrl = item.url
    isPlaying = true
    isPaused = false
    actionProc.command = [root.backendPath, "play-url", item.url, item.title || "", item.artist || "", item.duration || ""]
    actionProc.running = true
  }

  function setQueue(items) {
    queueTracks = items || []
    queueIndex = -1
    setQueueProc.command = [root.backendPath, "set-queue", JSON.stringify(items || [])]
    setQueueProc.running = true
  }

  function playFromFavorites(index) {
    if (index < 0 || index >= favorites.length) return
    var item = favorites[index]
    playTrack(item)

    if (autoPlayQueue) {
      // Smart Autoplay Queue: follow with subsequent favorites, wrapping around
      var newQueue = []
      for (var i = index + 1; i < favorites.length; i++) {
        newQueue.push(favorites[i])
      }
      for (var j = 0; j < index; j++) {
        newQueue.push(favorites[j])
      }
      setQueue(newQueue)
    }
  }

  function playFromSearch(index) {
    if (index < 0 || index >= searchResults.length) return
    var item = searchResults[index]
    playTrack(item)

    if (autoPlayQueue) {
      // Smart Autoplay Queue: follow with subsequent search results
      var newQueue = []
      for (var i = index + 1; i < searchResults.length; i++) {
        newQueue.push(searchResults[i])
      }
      if (newQueue.length > 0) {
        setQueue(newQueue)
      }
    }
  }

  function playFromQueue(index) {
    if (index < 0 || index >= queueTracks.length) return
    var item = queueTracks[index]
    playTrack(item)

    var newQueue = []
    for (var i = index + 1; i < queueTracks.length; i++) {
      newQueue.push(queueTracks[i])
    }
    setQueue(newQueue)
  }

  function queueTrack(item) {
    if (!item || !item.url) return
    isBusy = true
    actionProc.command = [root.backendPath, "queue-url", item.url, item.title || "", item.artist || "", item.duration || ""]
    actionProc.running = true
    Qt.callLater(root.refreshQueue)
  }

  function clearQueue() {
    execAction("queue-clear")
    queueTracks = []
    queueIndex = -1
  }

  function restartSession() {
    isBusy = true
    currentTitle = ""
    currentArtist = ""
    isPlaying = false
    isPaused = false
    execAction("restart-session")
    root.refreshQueue()
    root.refreshFavorites()
    root.refreshPrefs()
  }

  function toggleFavorite(item) {
    if (!item) return
    var jsonStr = JSON.stringify(item)
    favToggleProc.command = [root.backendPath, "favorites-toggle", jsonStr]
    favToggleProc.running = true
  }

  function isTrackFavorite(item) {
    if (!item) return false
    var key = item.id || item.url || ""
    for (var i = 0; i < favorites.length; i++) {
      if ((favorites[i].id || favorites[i].url) === key) return true
    }
    return false
  }

  function setVolume(pct) {
    volume = Math.max(0, Math.min(100, Math.round(pct)))
    execActionWithArg("volume", String(volume))
  }

  function setActiveTab(tabId) {
    if (activeTab === tabId) return
    activeTab = tabId
    playSound("click")
    setPrefProc.command = [root.backendPath, "set-pref", "activeTab", JSON.stringify(tabId)]
    setPrefProc.running = true
    if (tabId === "queue") root.refreshQueue()
    if (tabId === "playlists") root.refreshPlaylists()
    if (tabId === "offline") root.refreshDownloads()
  }

  function toggleSound() {
    soundEnabled = !soundEnabled
    setPrefProc.command = [root.backendPath, "set-pref", "soundEnabled", JSON.stringify(soundEnabled)]
    setPrefProc.running = true
  }

  function toggleAutoPlay() {
    autoPlayQueue = !autoPlayQueue
    playSound("click")
    setPrefProc.command = [root.backendPath, "set-pref", "autoPlayQueue", JSON.stringify(autoPlayQueue)]
    setPrefProc.running = true
  }

  function toggleVisualizer() {
    visualizerEnabled = !visualizerEnabled
    playSound("click")
    setPrefProc.command = [root.backendPath, "set-pref", "visualizerEnabled", JSON.stringify(visualizerEnabled)]
    setPrefProc.running = true
  }

  function startSearch(query) {
    var trimmed = (query || "").trim()
    if (!trimmed || trimmed === lastQuery) return
    lastQuery = trimmed
    isSearching = true
    searchProc.query = trimmed
    searchProc.running = true
  }

  function execAction(action) {
    actionProc.command = [root.backendPath, action]
    actionProc.running = true
  }

  function execActionWithArg(action, arg) {
    actionProc.command = [root.backendPath, action, arg]
    actionProc.running = true
  }

  function parseStatus(raw) {
    try {
      if (!raw || typeof raw !== "string") return
      var data = JSON.parse(raw)
      root.isPlaying = data.state === "playing"
      root.isPaused = data.state === "paused"
      root.isBusy = false

      if (data.track) {
        root.currentTitle = data.track.title || ""
        root.currentArtist = data.track.artist || ""
        root.currentUrl = data.track.path || data.track.url || ""
        root.currentTrackIsOffline = data.track.isOffline === true || (data.track.path && data.track.path.indexOf("/") === 0)
      }

      if (data.duration) {
        root.totalDurationSec = Math.round(data.duration)
      }
      if (data.position !== undefined) {
        root.currentPositionSec = Math.round(data.position)
      }
      if (data.volume !== undefined) {
        root.volume = Math.round(data.volume)
      }
      if (data.preferences) {
        applyPrefs(data.preferences)
      }
    } catch (e) {
      // Ignored
    }
  }

  function applyPrefs(prefs) {
    if (!prefs) return
    if (prefs.volume !== undefined && !volSlider.dragging) {
      root.volume = Math.round(prefs.volume)
    }
    if (prefs.activeTab) {
      if (prefs.activeTab === "favorites") {
        root.activeTab = "playlists"
      } else if (prefs.activeTab === "search" || prefs.activeTab === "queue" || prefs.activeTab === "playlists" || prefs.activeTab === "offline") {
        root.activeTab = prefs.activeTab
      }
    }
    if (prefs.soundEnabled !== undefined) {
      root.soundEnabled = prefs.soundEnabled === true
    }
    if (prefs.autoPlayQueue !== undefined) {
      root.autoPlayQueue = prefs.autoPlayQueue === true
    }
    if (prefs.visualizerEnabled !== undefined) {
      root.visualizerEnabled = prefs.visualizerEnabled === true
    }
    if (prefs.cosmicTheme !== undefined) {
      root.cosmicTheme = parseInt(prefs.cosmicTheme) || 0
    }
  }

  function parsePrefs(raw) {
    try {
      if (!raw || typeof raw !== "string") return
      applyPrefs(JSON.parse(raw))
    } catch (e) {
      // Ignored
    }
  }

  function formatTime(secs) {
    if (!secs || secs < 0) return "0:00"
    var m = Math.floor(secs / 60)
    var s = Math.floor(secs % 60)
    return m + ":" + (s < 10 ? "0" : "") + s
  }

  visible: true
  implicitWidth: iconContainer.width
  implicitHeight: bar ? bar.barSize : Style.bar.sizeHorizontal

  // Power-conscious reactive polling: runs only when open or active
  Timer {
    interval: root.opened ? 1500 : (root.isPlaying || root.isDownloading ? 3500 : 12000)
    running: root.opened || root.isPlaying || root.isDownloading
    repeat: true
    onTriggered: {
      root.refreshStatus()
      if (root.opened) {
        if (root.activeTab === "queue") root.refreshQueue()
        if (root.activeTab === "playlists") root.refreshPlaylists()
        if (root.activeTab === "offline" || root.isDownloading) root.refreshDownloads()
      }
    }
  }

  // File watchers for real-time status and preferences updates
  FileView {
    path: root.statusPath
    watchChanges: true
    atomicWrites: true
    printErrors: false
    onLoaded: root.parseStatus(text())
    onFileChanged: reload()
  }

  FileView {
    path: root.prefsPath
    watchChanges: true
    atomicWrites: true
    printErrors: false
    onLoaded: root.parsePrefs(text())
    onFileChanged: reload()
  }

  Process {
    id: statusProc
    command: [root.backendPath, "status"]
    stdout: StdioCollector {
      waitForEnd: true
      onTextChanged: if (text) root.parseStatus(text)
    }
  }

  Process {
    id: prefsProc
    command: [root.backendPath, "get-prefs"]
    stdout: StdioCollector {
      waitForEnd: true
      onTextChanged: if (text) root.parsePrefs(text)
    }
  }

  Process {
    id: setPrefProc
    command: []
  }

  Process {
    id: actionProc
    command: []
    onExited: root.refreshStatus()
  }

  Process {
    id: soundProc
    command: []
  }

  Process {
    id: queueProc
    command: [root.backendPath, "queue-list"]
    stdout: StdioCollector {
      id: queueOut
      waitForEnd: true
    }
    onExited: function(exitCode) {
      if (exitCode === 0 && queueOut.text) {
        try {
          var parsed = JSON.parse(queueOut.text)
          root.queueTracks = parsed.tracks || []
          root.queueIndex = parsed.currentIndex !== undefined ? parsed.currentIndex : -1
        } catch (e) {
          root.queueTracks = []
        }
      }
    }
  }

  Process {
    id: favProc
    command: [root.backendPath, "favorites-list"]
    stdout: StdioCollector {
      id: favOut
      waitForEnd: true
    }
    onExited: function(exitCode) {
      if (exitCode === 0 && favOut.text) {
        try {
          root.favorites = JSON.parse(favOut.text) || []
        } catch (e) {
          root.favorites = []
        }
      }
    }
  }

  Process {
    id: favToggleProc
    command: []
    stdout: StdioCollector {
      id: favToggleOut
      waitForEnd: true
    }
    onExited: function(exitCode) {
      if (exitCode === 0 && favToggleOut.text) {
        try {
          root.favorites = JSON.parse(favToggleOut.text) || []
        } catch (e) {
          // Ignored
        }
      }
    }
  }

  Process {
    id: prefetchProc
    command: []
  }

  Process {
    id: setQueueProc
    command: []
  }

  Process {
    id: playlistListProc
    command: [root.backendPath, "playlist-list"]
    stdout: StdioCollector {
      id: plListOut
      waitForEnd: true
    }
    onExited: function(exitCode) {
      if (exitCode === 0 && plListOut.text) {
        try {
          var parsed = JSON.parse(plListOut.text)
          root.playlists = parsed.playlists || []
        } catch (e) {
          root.playlists = []
        }
      }
    }
  }

  Process {
    id: playlistGetProc
    property string targetId: ""
    command: [root.backendPath, "playlist-get", targetId]
    stdout: StdioCollector {
      id: plGetOut
      waitForEnd: true
    }
    onExited: function(exitCode) {
      if (exitCode === 0 && plGetOut.text) {
        try {
          var parsed = JSON.parse(plGetOut.text)
          if (parsed.playlist) {
            root.selectedPlaylist = parsed.playlist
            root.isInPlaylistDetail = true
          }
        } catch (e) {}
      }
    }
  }

  Process {
    id: playlistActionProc
    command: []
    onExited: {
      root.refreshPlaylists()
      if (root.selectedPlaylist && root.selectedPlaylist.id) {
        root.openPlaylist(root.selectedPlaylist)
      }
    }
  }

  Process {
    id: downloadListProc
    command: [root.backendPath, "download-list"]
    stdout: StdioCollector {
      id: dlListOut
      waitForEnd: true
    }
    onExited: function(exitCode) {
      if (exitCode === 0 && dlListOut.text) {
        try {
          var parsed = JSON.parse(dlListOut.text)
          root.downloads = parsed.downloads || []
          root.downloadingMap = parsed.downloading || {}
          var dMap = {}
          for (var i = 0; i < root.downloads.length; i++) {
            var d = root.downloads[i]
            if (d.id) dMap[d.id] = true
            if (d.url) dMap[d.url] = true
          }
          root.downloadedMap = dMap
          root.isDownloading = Object.keys(root.downloadingMap).length > 0
        } catch (e) {
          root.downloads = []
        }
      }
    }
  }

  Process {
    id: downloadActionProc
    command: []
    onExited: root.refreshDownloads()
  }

  function prefetchTrack(url) {
    if (!url || prefetchProc.running) return
    prefetchProc.command = [root.backendPath, "prefetch", url]
    prefetchProc.running = true
  }

  Process {
    id: searchProc
    property string query: ""
    command: [root.backendPath, "search", query, "6"]
    stdout: StdioCollector {
      id: searchOut
      waitForEnd: true
    }
    onExited: function(exitCode) {
      root.isSearching = false
      if (exitCode === 0 && searchOut.text) {
        try {
          var parsed = JSON.parse(searchOut.text)
          root.searchResults = parsed.results || []
          if (root.searchResults.length > 0 && root.searchResults[0].url) {
            root.prefetchTrack(root.searchResults[0].url)
          }
        } catch (e) {
          root.searchResults = []
        }
      }
    }
  }

  IpcHandler {
    target: root.ipcTarget
    function open() { root.open() }
    function close() { root.close() }
    function toggle() { root.toggle() }
    function play() { root.togglePlayPause() }
    function next() { root.nextTrack() }
    function prev() { root.prevTrack() }
  }

  // Bar Widget: Icon ONLY
  Item {
    id: iconContainer
    width: Style.bar.statusSlot
    height: Style.bar.statusSlot
    anchors.verticalCenter: parent.verticalCenter

    Rectangle {
      id: iconBg
      anchors.fill: parent
      radius: width / 2
      color: root.isPlaying
        ? Style.selectedFillFor(root.foreground, root.accent)
        : (barMouse.containsMouse ? Qt.rgba(root.foreground.r, root.foreground.g, root.foreground.b, 0.12) : "transparent")
    }

    Text {
      id: iconLabel
      visible: !root.isPlaying || root.isBusy
      anchors.centerIn: parent
      text: root.isBusy ? "󰑮" : "󱑼"
      color: root.isPlaying ? root.accent : (root.bar ? root.bar.barForeground : Commons.Color.foreground)
      font.family: root.fontFamily
      font.pixelSize: Style.font.icon

      RotationAnimation on rotation {
        running: root.isBusy || (root.isPlaying && root.activeTab === "search" && root.isSearching)
        loops: Animation.Infinite
        from: 0
        to: 360
        duration: 1200
      }
    }

    // Live Animated Mini Equalizer in Top Bar Slot
    Row {
      visible: root.isPlaying && !root.isBusy
      anchors.centerIn: parent
      spacing: Style.space(1.5)

      Repeater {
        model: 4

        Rectangle {
          width: Style.space(2.5)
          radius: width / 2
          color: root.cosmicTheme === 1 ? "#fbbf24" : (root.cosmicTheme === 2 ? "#34d399" : root.accent)
          anchors.bottom: parent.bottom

          SequentialAnimation on height {
            running: root.isPlaying && !root.isBusy
            loops: Animation.Infinite
            NumberAnimation {
              from: Style.space(3)
              to: Style.space([13, 16, 11, 14][index])
              duration: [320, 240, 280, 210][index]
              easing.type: Easing.InOutQuad
            }
            NumberAnimation {
              from: Style.space([13, 16, 11, 14][index])
              to: Style.space(3)
              duration: [320, 240, 280, 210][index]
              easing.type: Easing.InOutQuad
            }
          }
        }
      }
    }

    MouseArea {
      id: barMouse
      anchors.fill: parent
      hoverEnabled: true
      acceptedButtons: Qt.LeftButton | Qt.RightButton
      cursorShape: Qt.PointingHandCursor

      onEntered: {
        if (root.bar) {
          var tip = root.isPlaying
            ? (root.currentTitle ? (root.currentTitle + (root.currentArtist ? " — " + root.currentArtist : "")) : "Playing music")
            : (root.isPaused ? "Paused: " + root.currentTitle : "OmaOpus - YouTube Player")
          root.bar.showTooltip(root, tip)
        }
      }
      onExited: {
        if (root.bar) root.bar.hideTooltip(root)
      }

      onClicked: function(mouse) {
        if (mouse.button === Qt.RightButton) {
          root.togglePlayPause()
        } else {
          root.toggle()
        }
      }
    }
  }

  // Interactive Dropdown Panel
  KeyboardPanel {
    id: panel
    anchorItem: iconContainer
    owner: root
    bar: root.bar
    open: root.opened
    focusTarget: searchField
    contentWidth: panel.fittedContentWidth(Style.space(420))
    contentHeight: panel.fittedContentHeight(mainColumn.implicitHeight, Style.space(600))

    onOpenChanged: {
      if (open) {
        root.refreshStatus()
        root.refreshPrefs()
        if (root.activeTab === "queue") root.refreshQueue()
        if (root.activeTab === "playlists") root.refreshPlaylists()
        if (root.activeTab === "offline") root.refreshDownloads()
      }
    }

    Column {
      id: mainColumn
      width: parent.width
      spacing: Style.space(10)
      topPadding: Style.space(12)
      bottomPadding: Style.space(10)
      leftPadding: Style.space(14)
      rightPadding: Style.space(14)

      // Header row
      Item {
        width: parent.width - Style.space(28)
        height: Style.space(32)

        Text {
          anchors.left: parent.left
          anchors.verticalCenter: parent.verticalCenter
          text: "󱑽 OmaOpus"
          color: root.foreground
          font.family: root.fontFamily
          font.pixelSize: Style.font.title
          font.bold: true
        }

        Row {
          anchors.right: parent.right
          anchors.verticalCenter: parent.verticalCenter
          spacing: Style.space(6)

          // Spectrum Equalizer Visualizer Toggle Button
          PanelActionButton {
            id: visualizerToggleBtn
            iconText: root.visualizerEnabled ? "󰺢" : "󰺠"
            tooltipText: root.visualizerEnabled ? "Vizualizator spectru: PORNIT" : "Vizualizator spectru: OPRIT"
            anchors.verticalCenter: parent.verticalCenter
            onClicked: root.toggleVisualizer()
          }

          // Autoplay Queue Toggle Button
          PanelActionButton {
            id: autoplayToggleBtn
            iconText: root.autoPlayQueue ? "󰈑" : "󰈒"
            tooltipText: root.autoPlayQueue ? "Redare automată coadă: PORNITĂ" : "Redare automată coadă: OPRITĂ"
            anchors.verticalCenter: parent.verticalCenter
            onClicked: root.toggleAutoPlay()
          }

          // Sound Toggle Button
          PanelActionButton {
            id: soundToggleBtn
            iconText: root.soundEnabled ? "󰕾" : "󰝟"
            tooltipText: root.soundEnabled ? "Dezactivează indicii audio" : "Activează indicii audio"
            anchors.verticalCenter: parent.verticalCenter
            onClicked: root.toggleSound()
          }

          // Restart Instance Button
          PanelActionButton {
            id: restartBtn
            iconText: "󰑐"
            tooltipText: "Repornește sesiunea"
            anchors.verticalCenter: parent.verticalCenter
            onClicked: root.restartSession()
          }

          // Close dropdown
          PanelActionButton {
            id: closeBtn
            iconText: "󰅖"
            tooltipText: "Închide panoul"
            anchors.verticalCenter: parent.verticalCenter
            onClicked: root.close()
          }
        }
      }

      // Tab switcher bar (Search | Queue | Playlists | Offline)
      Row {
        id: tabNavRow
        width: parent.width - Style.space(28)
        spacing: Style.space(6)

        Repeater {
          model: [
            { id: "search", icon: "󰍉", label: "Găsește", count: 0, tooltip: "Găsește pe YouTube Music" },
            { id: "queue", icon: "󰒮", label: "Coadă", count: root.queueTracks.length, tooltip: "Coadă de redare" },
            { id: "playlists", icon: "󱍙", label: "Playlist-uri", count: root.playlists.length, tooltip: "Playlist-uri" },
            { id: "offline", icon: "󰇚", label: "Offline", count: root.downloads.length, tooltip: "Descărcări offline" }
          ]

          Rectangle {
            id: tabBox
            width: Math.floor((tabNavRow.width - (3 * tabNavRow.spacing)) / 4)
            height: Style.space(42)
            radius: Style.cornerRadius
            clip: true

            color: root.activeTab === modelData.id
              ? Style.selectedFillFor(root.foreground, root.accent)
              : (tabMouse.containsMouse ? Qt.rgba(root.foreground.r, root.foreground.g, root.foreground.b, 0.08) : Qt.rgba(root.foreground.r, root.foreground.g, root.foreground.b, 0.03))

            border.color: root.activeTab === modelData.id ? root.accent : (tabMouse.containsMouse ? Qt.rgba(root.foreground.r, root.foreground.g, root.foreground.b, 0.22) : Qt.rgba(root.foreground.r, root.foreground.g, root.foreground.b, 0.10))
            border.width: root.activeTab === modelData.id ? 1.5 : 1

            Column {
              anchors.centerIn: parent
              spacing: Style.space(2)

              Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: modelData.icon
                color: root.activeTab === modelData.id ? root.accent : (tabMouse.containsMouse ? root.foreground : root.dim)
                font.family: root.fontFamily
                font.pixelSize: Style.font.body * 1.15
              }

              Text {
                anchors.horizontalCenter: parent.horizontalCenter
                width: tabBox.width - Style.space(8)
                horizontalAlignment: Text.AlignHCenter
                text: modelData.label
                color: root.activeTab === modelData.id ? root.foreground : root.muted
                font.family: root.fontFamily
                font.pixelSize: Style.font.caption * 0.85
                font.bold: root.activeTab === modelData.id
                elide: Text.ElideRight
                maximumLineCount: 1
              }
            }

            // Notification count badge (shows only when count > 0)
            Rectangle {
              visible: modelData.count > 0
              anchors.top: parent.top
              anchors.right: parent.right
              anchors.margins: Style.space(3)
              width: Math.max(Style.space(15), badgeText.implicitWidth + Style.space(6))
              height: Style.space(15)
              radius: height / 2
              color: root.accent

              Text {
                id: badgeText
                anchors.centerIn: parent
                text: String(modelData.count)
                color: "#080b13"
                font.family: root.fontFamily
                font.pixelSize: Style.font.caption * 0.72
                font.bold: true
              }
            }

            MouseArea {
              id: tabMouse
              anchors.fill: parent
              hoverEnabled: true
              cursorShape: Qt.PointingHandCursor
              onEntered: {
                if (root.bar) {
                  root.bar.showTooltip(tabBox, modelData.tooltip + (modelData.count > 0 ? " (" + modelData.count + ")" : ""))
                }
              }
              onExited: {
                if (root.bar) root.bar.hideTooltip(tabBox)
              }
              onClicked: root.setActiveTab(modelData.id)
            }
          }
        }
      }

      // Now Playing Hero Card
      Rectangle {
        width: parent.width - Style.space(28)
        height: root.currentTitle ? Style.space(106) : Style.space(56)
        radius: Style.cornerRadius
        color: Style.selectedFillFor(root.foreground, root.accent)
        clip: true

        Column {
          anchors.fill: parent
          anchors.margins: Style.space(10)
          spacing: Style.space(4)

          Text {
            width: parent.width
            text: (root.currentTrackIsOffline ? "󰇚 " : "") + (root.currentTitle ? root.currentTitle : "Nicio melodie nu se redă")
            textFormat: Text.PlainText
            color: root.foreground
            font.family: root.fontFamily
            font.pixelSize: Style.font.body
            font.bold: true
            elide: Text.ElideRight
          }

          Text {
            width: parent.width
            text: (root.currentTrackIsOffline ? "[OFFLINE] " : "") + (root.currentArtist ? (root.currentArtist + (root.totalDurationSec > 0 ? "  ·  " + root.formatTime(root.currentPositionSec) + " / " + root.formatTime(root.totalDurationSec) : "")) : "Găsește piese sau alege din playlist-urile de mai jos")
            textFormat: Text.PlainText
            color: root.dim
            font.family: root.fontFamily
            font.pixelSize: Style.font.caption
            elide: Text.ElideRight
          }

          Row {
            visible: root.currentTitle !== ""
            spacing: Style.space(16)
            anchors.horizontalCenter: parent.horizontalCenter

            PanelActionButton {
              id: favHeaderBtn
              iconText: root.isTrackFavorite({ id: root.currentUrl, url: root.currentUrl }) ? "󰋑" : "󰋔"
              tooltipText: root.isTrackFavorite({ id: root.currentUrl, url: root.currentUrl }) ? "La favorite" : "Adaugă la favorite"
              size: Style.space(24)
              anchors.verticalCenter: parent.verticalCenter
              onClicked: {
                root.toggleFavorite({
                  id: root.currentUrl,
                  title: root.currentTitle,
                  artist: root.currentArtist,
                  url: root.currentUrl,
                  duration: root.formatTime(root.totalDurationSec)
                })
              }
            }

            PanelActionButton {
              iconText: "󰒮"
              tooltipText: "Piesa anterioară / Repornește"
              size: Style.space(24)
              anchors.verticalCenter: parent.verticalCenter
              onClicked: root.prevTrack()
            }

            PanelActionButton {
              iconText: root.isBusy ? "󰑮" : (root.isPlaying ? "󰏤" : "󰐊")
              tooltipText: root.isPlaying ? "Pauză" : "Redă"
              size: Style.space(26)
              anchors.verticalCenter: parent.verticalCenter
              onClicked: root.togglePlayPause()
            }

            PanelActionButton {
              iconText: "󰒭"
              tooltipText: "Următoarea"
              size: Style.space(24)
              anchors.verticalCenter: parent.verticalCenter
              onClicked: root.nextTrack()
            }

            PanelActionButton {
              id: plHeaderBtn
              iconText: "󱍙"
              tooltipText: "Add to Playlist"
              size: Style.space(24)
              anchors.verticalCenter: parent.verticalCenter
              onClicked: {
                root.promptAddToPlaylist({
                  id: root.currentUrl,
                  title: root.currentTitle,
                  artist: root.currentArtist,
                  url: root.currentUrl,
                  duration: root.formatTime(root.totalDurationSec)
                })
              }
            }

            PanelActionButton {
              id: dlHeaderBtn
              iconText: root.isCurrentTrackDownloading() ? "󰑮" : (root.isCurrentTrackDownloaded() ? "󰄬" : "󰇚")
              tooltipText: root.isCurrentTrackDownloaded() ? "Descărcată (gata offline)" : (root.isCurrentTrackDownloading() ? "Se descarcă..." : "Descarcă pentru redare offline")
              size: Style.space(24)
              anchors.verticalCenter: parent.verticalCenter
              onClicked: {
                if (!root.isCurrentTrackDownloaded() && !root.isCurrentTrackDownloading()) {
                  root.downloadCurrentTrack()
                }
              }
            }
          }
        }
      }

      // 32-Band Spectrum Equalizer Visualizer
      CosmicVisualizer {
        id: cosmicVis
        visible: root.visualizerEnabled
        width: parent.width - Style.space(28)
        height: Style.space(82)
        isPlaying: root.isPlaying
        isPaused: root.isPaused
        panelOpened: root.opened
        volume: root.volume
        colorTheme: root.cosmicTheme
        enginePath: root.backendPath.replace(/oma-player$/, "oma-visualizer-engine")
        onThemeToggled: {
          root.cosmicTheme = colorTheme
          setPrefProc.command = [root.backendPath, "set-pref", "cosmicTheme", String(colorTheme)]
          setPrefProc.running = true
        }
      }

      // Volume Slider
      Row {
        width: parent.width - Style.space(28)
        spacing: Style.space(8)

        Text {
          text: root.volume === 0 ? "󰝟" : (root.volume < 50 ? "󰕿" : "󰕾")
          color: root.dim
          font.family: root.fontFamily
          font.pixelSize: Style.font.body
          anchors.verticalCenter: parent.verticalCenter
        }

        PanelSlider {
          id: volSlider
          bar: root.bar
          minimum: 0
          maximum: 100
          value: root.volume
          width: parent.width - Style.space(70)
          anchors.verticalCenter: parent.verticalCenter
          onMoved: function(val) { root.setVolume(val) }
        }

        Text {
          text: root.volume + "%"
          color: root.dim
          font.family: root.fontFamily
          font.pixelSize: Style.font.caption
          anchors.verticalCenter: parent.verticalCenter
        }
      }

      PanelSeparator {
        width: parent.width - Style.space(28)
      }

      // TAB 1: SEARCH
      Column {
        visible: root.activeTab === "search"
        width: parent.width
        spacing: Style.space(8)

        Row {
          width: parent.width - Style.space(28)
          spacing: Style.space(8)

          TextField {
            id: searchField
            width: parent.width - searchActionBtn.width - Style.space(8)
            placeholderText: "Găsește pe YouTube Music..."
            font.family: root.fontFamily
            font.pixelSize: Style.font.body

            onAccepted: root.startSearch(text)
            Keys.onDownPressed: {
              if (resultsList.count > 0) {
                resultsList.forceActiveFocus()
                resultsList.currentIndex = 0
              }
            }
            Keys.onEscapePressed: root.close()
          }

          PanelActionButton {
            id: searchActionBtn
            iconText: root.isSearching ? "󰑮" : "󰍉"
            tooltipText: "Găsește"
            anchors.verticalCenter: parent.verticalCenter
            onClicked: root.startSearch(searchField.text)
          }
        }

        ListView {
          id: resultsList
          width: parent.width - Style.space(28)
          height: Math.min(Style.space(190), Math.max(Style.space(48), count * Style.space(46)))
          clip: true
          model: root.searchResults

          Keys.onUpPressed: {
            if (currentIndex === 0) searchField.forceActiveFocus()
            else currentIndex--
          }
          Keys.onDownPressed: {
            if (currentIndex < count - 1) currentIndex++
          }
          Keys.onReturnPressed: {
            root.playFromSearch(currentIndex)
          }
          Keys.onEscapePressed: root.close()

          delegate: Rectangle {
            width: resultsList.width
            height: Style.space(44)
            radius: Style.cornerRadius
            color: resultsList.currentIndex === index
              ? Style.selectedFillFor(root.foreground, root.accent)
              : (mouseArea.containsMouse ? Qt.rgba(root.foreground.r, root.foreground.g, root.foreground.b, 0.08) : "transparent")

            MouseArea {
              id: mouseArea
              anchors.fill: parent
              hoverEnabled: true
              cursorShape: Qt.PointingHandCursor
              onContainsMouseChanged: {
                if (containsMouse && modelData && modelData.url) {
                  root.prefetchTrack(modelData.url)
                }
              }
              onClicked: {
                resultsList.currentIndex = index
                root.playFromSearch(index)
              }
            }

            Row {
              anchors.fill: parent
              anchors.leftMargin: Style.space(8)
              anchors.rightMargin: Style.space(8)
              spacing: Style.space(6)

              Text {
                text: "󰐊"
                color: resultsList.currentIndex === index ? root.foreground : root.muted
                font.family: root.fontFamily
                font.pixelSize: Style.font.caption
                anchors.verticalCenter: parent.verticalCenter
              }

              Column {
                width: parent.width - queueBtn.width - favRowBtn.width - dlRowBtn.width - plRowBtn.width - timeText.width - Style.space(38)
                anchors.verticalCenter: parent.verticalCenter
                spacing: Style.space(2)

                Text {
                  width: parent.width
                  text: modelData.title || ""
                  textFormat: Text.PlainText
                  color: root.foreground
                  font.family: root.fontFamily
                  font.pixelSize: Style.font.body
                  elide: Text.ElideRight
                }

                Text {
                  width: parent.width
                  text: modelData.artist || ""
                  textFormat: Text.PlainText
                  color: root.dim
                  font.family: root.fontFamily
                  font.pixelSize: Style.font.caption
                  elide: Text.ElideRight
                }
              }

              Text {
                id: timeText
                text: modelData.duration || ""
                color: root.muted
                font.family: root.fontFamily
                font.pixelSize: Style.font.caption
                anchors.verticalCenter: parent.verticalCenter
              }

              PanelActionButton {
                id: plRowBtn
                iconText: "󱍙"
                tooltipText: "Adaugă în playlist"
                size: Style.space(22)
                anchors.verticalCenter: parent.verticalCenter
                onClicked: root.promptAddToPlaylist(modelData)
              }

              PanelActionButton {
                id: dlRowBtn
                iconText: root.isTrackDownloading(modelData) ? "󰑮" : (root.isTrackDownloaded(modelData) ? "󰄬" : "󰇚")
                tooltipText: root.isTrackDownloaded(modelData) ? "Descărcată (gata offline)" : (root.isTrackDownloading(modelData) ? "Se descarcă..." : "Descarcă pentru redare offline")
                size: Style.space(22)
                anchors.verticalCenter: parent.verticalCenter
                onClicked: {
                  if (!root.isTrackDownloaded(modelData) && !root.isTrackDownloading(modelData)) {
                    root.downloadTrack(modelData)
                  }
                }
              }

              PanelActionButton {
                id: favRowBtn
                iconText: root.isTrackFavorite(modelData) ? "󰋑" : "󰋔"
                tooltipText: "Adaugă la favorite"
                size: Style.space(22)
                anchors.verticalCenter: parent.verticalCenter
                onClicked: root.toggleFavorite(modelData)
              }

              PanelActionButton {
                id: queueBtn
                iconText: "󰐍"
                tooltipText: "Urmează în coadă"
                size: Style.space(22)
                anchors.verticalCenter: parent.verticalCenter
                onClicked: root.queueTrack(modelData)
              }
            }
          }
        }

        Text {
          visible: !root.isSearching && root.searchResults.length === 0
          text: "Scrie numele unei piese mai sus și apasă Enter."
          color: root.muted
          font.family: root.fontFamily
          font.pixelSize: Style.font.caption
          horizontalAlignment: Text.AlignHCenter
          width: parent.width - Style.space(28)
        }
      }

      // TAB 2: QUEUE
      Column {
        visible: root.activeTab === "queue"
        width: parent.width
        spacing: Style.space(8)

        Row {
          width: parent.width - Style.space(28)
          Text {
            text: "COADA DE REDARE CURENTĂ"
            color: root.dim
            font.family: root.fontFamily
            font.pixelSize: Style.font.caption
            font.bold: true
            anchors.verticalCenter: parent.verticalCenter
          }
          Item {
            width: parent.width - x - clearQBtn.width
            height: 1
          }
          PanelActionButton {
            id: clearQBtn
            iconText: "󰅖"
            tooltipText: "Golește coada"
            size: Style.space(22)
            anchors.verticalCenter: parent.verticalCenter
            onClicked: root.clearQueue()
          }
        }

        ListView {
          id: queueList
          width: parent.width - Style.space(28)
          height: Math.min(Style.space(190), Math.max(Style.space(48), count * Style.space(46)))
          clip: true
          model: root.queueTracks

          delegate: Rectangle {
            width: queueList.width
            height: Style.space(44)
            radius: Style.cornerRadius
            color: root.queueIndex === index
              ? Style.selectedFillFor(root.foreground, root.accent)
              : (qMouse.containsMouse ? Qt.rgba(root.foreground.r, root.foreground.g, root.foreground.b, 0.08) : "transparent")

            MouseArea {
              id: qMouse
              anchors.fill: parent
              hoverEnabled: true
              cursorShape: Qt.PointingHandCursor
              onContainsMouseChanged: {
                if (containsMouse && modelData && modelData.url) {
                  root.prefetchTrack(modelData.url)
                }
              }
              onClicked: root.playFromQueue(index)
            }

            Row {
              anchors.fill: parent
              anchors.leftMargin: Style.space(8)
              anchors.rightMargin: Style.space(8)
              spacing: Style.space(6)

              Text {
                text: root.queueIndex === index ? "󰐊" : String(index + 1)
                color: root.queueIndex === index ? root.accent : root.muted
                font.family: root.fontFamily
                font.pixelSize: Style.font.caption
                anchors.verticalCenter: parent.verticalCenter
              }

              Column {
                width: parent.width - qDelBtn.width - qDlBtn.width - qPlBtn.width - Style.space(36)
                anchors.verticalCenter: parent.verticalCenter
                spacing: Style.space(2)

                Text {
                  width: parent.width
                  text: modelData.title || ""
                  textFormat: Text.PlainText
                  color: root.foreground
                  font.family: root.fontFamily
                  font.pixelSize: Style.font.body
                  elide: Text.ElideRight
                }

                Text {
                  width: parent.width
                  text: modelData.artist || ""
                  textFormat: Text.PlainText
                  color: root.dim
                  font.family: root.fontFamily
                  font.pixelSize: Style.font.caption
                  elide: Text.ElideRight
                }
              }

              PanelActionButton {
                id: qPlBtn
                iconText: "󱍙"
                tooltipText: "Adaugă în playlist"
                size: Style.space(22)
                anchors.verticalCenter: parent.verticalCenter
                onClicked: root.promptAddToPlaylist(modelData)
              }

              PanelActionButton {
                id: qDlBtn
                iconText: root.isTrackDownloading(modelData) ? "󰑮" : (root.isTrackDownloaded(modelData) ? "󰄬" : "󰇚")
                tooltipText: root.isTrackDownloaded(modelData) ? "Descărcată (gata offline)" : (root.isTrackDownloading(modelData) ? "Se descarcă..." : "Descarcă pentru redare offline")
                size: Style.space(22)
                anchors.verticalCenter: parent.verticalCenter
                onClicked: {
                  if (!root.isTrackDownloaded(modelData) && !root.isTrackDownloading(modelData)) {
                    root.downloadTrack(modelData)
                  }
                }
              }

              PanelActionButton {
                id: qDelBtn
                iconText: "󰅖"
                tooltipText: "Elimină din coadă"
                size: Style.space(22)
                anchors.verticalCenter: parent.verticalCenter
                onClicked: {
                  var updated = root.queueTracks.slice()
                  updated.splice(index, 1)
                  root.setQueue(updated)
                }
              }
            }
          }
        }

        Text {
          visible: root.queueTracks.length === 0
          text: "Coada este goală. Găsește piese și apasă 󰐍 pentru a adăuga."
          color: root.muted
          font.family: root.fontFamily
          font.pixelSize: Style.font.caption
          horizontalAlignment: Text.AlignHCenter
          width: parent.width - Style.space(28)
        }
      }

      // TAB 3: PLAYLISTS
      Column {
        visible: root.activeTab === "playlists"
        width: parent.width
        spacing: Style.space(8)

        // Sub-view 1: Inside Playlist Detail
        Column {
          visible: root.isInPlaylistDetail && root.selectedPlaylist !== null
          width: parent.width
          spacing: Style.space(8)

          Row {
            width: parent.width - Style.space(28)
            spacing: Style.space(6)

            PanelActionButton {
              iconText: "󰁍"
              tooltipText: "Înapoi la playlist-uri"
              size: Style.space(24)
              anchors.verticalCenter: parent.verticalCenter
              onClicked: root.closePlaylistDetail()
            }

            Text {
              width: parent.width - x - plPlayAllBtn.width - plShuffleBtn.width - (root.selectedPlaylist && !root.selectedPlaylist.isFavorites ? plDelBtn.width + Style.space(6) : 0) - Style.space(16)
              text: (root.selectedPlaylist ? (root.selectedPlaylist.name || "Playlist") : "Playlist") + " (" + ((root.selectedPlaylist && root.selectedPlaylist.tracks) ? root.selectedPlaylist.tracks.length : 0) + ")"
              textFormat: Text.PlainText
              color: root.foreground
              font.family: root.fontFamily
              font.pixelSize: Style.font.body
              font.bold: true
              elide: Text.ElideRight
              anchors.verticalCenter: parent.verticalCenter
            }

            PanelActionButton {
              id: plShuffleBtn
              visible: root.selectedPlaylist && root.selectedPlaylist.tracks && root.selectedPlaylist.tracks.length > 0
              iconText: "󰒝"
              tooltipText: "Amestecă și redă"
              size: Style.space(24)
              anchors.verticalCenter: parent.verticalCenter
              onClicked: root.playPlaylist(root.selectedPlaylist, 0, true)
            }

            PanelActionButton {
              id: plPlayAllBtn
              visible: root.selectedPlaylist && root.selectedPlaylist.tracks && root.selectedPlaylist.tracks.length > 0
              iconText: "󰐊"
              tooltipText: "Redă tot"
              size: Style.space(24)
              anchors.verticalCenter: parent.verticalCenter
              onClicked: root.playPlaylist(root.selectedPlaylist, 0, false)
            }

            PanelActionButton {
              id: plDelBtn
              visible: root.selectedPlaylist && !root.selectedPlaylist.isFavorites
              iconText: "󰅖"
              tooltipText: "Șterge playlist-ul"
              size: Style.space(24)
              anchors.verticalCenter: parent.verticalCenter
              onClicked: root.deletePlaylist(root.selectedPlaylist)
            }
          }

          ListView {
            id: plTracksList
            width: parent.width - Style.space(28)
            height: Math.min(Style.space(190), Math.max(Style.space(48), count * Style.space(46)))
            clip: true
            model: root.selectedPlaylist ? (root.selectedPlaylist.tracks || []) : []

            delegate: Rectangle {
              width: plTracksList.width
              height: Style.space(44)
              radius: Style.cornerRadius
              color: plTrackMouse.containsMouse ? Qt.rgba(root.foreground.r, root.foreground.g, root.foreground.b, 0.08) : "transparent"

              MouseArea {
                id: plTrackMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.playPlaylist(root.selectedPlaylist, index, false)
              }

              Row {
                anchors.fill: parent
                anchors.leftMargin: Style.space(8)
                anchors.rightMargin: Style.space(8)
                spacing: Style.space(6)

                Text {
                  text: String(index + 1)
                  color: root.muted
                  font.family: root.fontFamily
                  font.pixelSize: Style.font.caption
                  anchors.verticalCenter: parent.verticalCenter
                }

                Column {
                  width: parent.width - plTrackRemoveBtn.width - plTrackDlBtn.width - plTrackQBtn.width - timeTextPl.width - Style.space(38)
                  anchors.verticalCenter: parent.verticalCenter
                  spacing: Style.space(2)

                  Text {
                    width: parent.width
                    text: modelData.title || ""
                    textFormat: Text.PlainText
                    color: root.foreground
                    font.family: root.fontFamily
                    font.pixelSize: Style.font.body
                    elide: Text.ElideRight
                  }

                  Text {
                    width: parent.width
                    text: modelData.artist || ""
                    textFormat: Text.PlainText
                    color: root.dim
                    font.family: root.fontFamily
                    font.pixelSize: Style.font.caption
                    elide: Text.ElideRight
                  }
                }

                Text {
                  id: timeTextPl
                  text: modelData.duration || ""
                  color: root.muted
                  font.family: root.fontFamily
                  font.pixelSize: Style.font.caption
                  anchors.verticalCenter: parent.verticalCenter
                }

                PanelActionButton {
                  id: plTrackDlBtn
                  iconText: root.isTrackDownloading(modelData) ? "󰑮" : (root.isTrackDownloaded(modelData) ? "󰄬" : "󰇚")
                  tooltipText: root.isTrackDownloaded(modelData) ? "Descărcată (gata offline)" : (root.isTrackDownloading(modelData) ? "Se descarcă..." : "Descarcă pentru redare offline")
                  size: Style.space(22)
                  anchors.verticalCenter: parent.verticalCenter
                  onClicked: {
                    if (!root.isTrackDownloaded(modelData) && !root.isTrackDownloading(modelData)) {
                      root.downloadTrack(modelData)
                    }
                  }
                }

                PanelActionButton {
                  id: plTrackQBtn
                  iconText: "󰐍"
                  tooltipText: "Urmează în coadă"
                  size: Style.space(22)
                  anchors.verticalCenter: parent.verticalCenter
                  onClicked: root.queueTrack(modelData)
                }

                PanelActionButton {
                  id: plTrackRemoveBtn
                  iconText: "󰅖"
                  tooltipText: "Elimină din playlist"
                  size: Style.space(22)
                  anchors.verticalCenter: parent.verticalCenter
                  onClicked: root.removeTrackFromPlaylist(root.selectedPlaylist.id, modelData.id || modelData.url)
                }
              }
            }
          }

          Text {
            visible: !root.selectedPlaylist || !root.selectedPlaylist.tracks || root.selectedPlaylist.tracks.length === 0
            text: "Nicio piesă în acest playlist încă. Adaugă piese din Găsire sau Coadă."
            color: root.muted
            font.family: root.fontFamily
            font.pixelSize: Style.font.caption
            horizontalAlignment: Text.AlignHCenter
            width: parent.width - Style.space(28)
          }
        }

        // Sub-view 2: All Playlists List
        Column {
          visible: !root.isInPlaylistDetail || root.selectedPlaylist === null
          width: parent.width
          spacing: Style.space(8)

          Row {
            width: parent.width - Style.space(28)
            Text {
              text: "PLAYLIST-URI (" + root.playlists.length + ")"
              color: root.dim
              font.family: root.fontFamily
              font.pixelSize: Style.font.caption
              font.bold: true
              anchors.verticalCenter: parent.verticalCenter
            }
            Item {
              width: parent.width - x - newPlToggleBtn.width
              height: 1
            }
            PanelActionButton {
              id: newPlToggleBtn
              iconText: root.showNewPlaylistInput ? "󰅖" : "󰐍"
              tooltipText: root.showNewPlaylistInput ? "Anulează" : "Playlist nou"
              size: Style.space(22)
              anchors.verticalCenter: parent.verticalCenter
              onClicked: {
                root.showNewPlaylistInput = !root.showNewPlaylistInput
                if (root.showNewPlaylistInput) {
                  newPlNameField.text = ""
                  newPlNameField.forceActiveFocus()
                }
              }
            }
          }

          // Inline New Playlist Input Field
          Row {
            visible: root.showNewPlaylistInput
            width: parent.width - Style.space(28)
            spacing: Style.space(6)

            TextField {
              id: newPlNameField
              width: parent.width - createPlConfirmBtn.width - Style.space(6)
              placeholderText: "Nume playlist..."
              font.family: root.fontFamily
              font.pixelSize: Style.font.body
              onAccepted: root.createPlaylist(text)
            }

            PanelActionButton {
              id: createPlConfirmBtn
              iconText: "󰄬"
              tooltipText: "Creează playlist"
              size: Style.space(24)
              anchors.verticalCenter: parent.verticalCenter
              onClicked: root.createPlaylist(newPlNameField.text)
            }
          }

          ListView {
            id: plMasterList
            width: parent.width - Style.space(28)
            height: Math.min(Style.space(190), Math.max(Style.space(48), count * Style.space(46)))
            clip: true
            model: root.playlists

            delegate: Rectangle {
              width: plMasterList.width
              height: Style.space(44)
              radius: Style.cornerRadius
              color: plItemMouse.containsMouse ? Qt.rgba(root.foreground.r, root.foreground.g, root.foreground.b, 0.08) : "transparent"

              MouseArea {
                id: plItemMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.openPlaylist(modelData)
              }

              Row {
                anchors.fill: parent
                anchors.leftMargin: Style.space(8)
                anchors.rightMargin: Style.space(8)
                spacing: Style.space(8)

                Text {
                  text: modelData.icon || "󱍙"
                  color: modelData.isFavorites ? root.accent : root.dim
                  font.family: root.fontFamily
                  font.pixelSize: Style.font.body
                  anchors.verticalCenter: parent.verticalCenter
                }

                Column {
                  width: parent.width - (modelData.isFavorites ? 0 : plItemDelBtn.width + Style.space(6)) - countPlText.width - Style.space(24)
                  anchors.verticalCenter: parent.verticalCenter
                  spacing: Style.space(2)

                  Text {
                    width: parent.width
                    text: modelData.name || ""
                    textFormat: Text.PlainText
                    color: root.foreground
                    font.family: root.fontFamily
                    font.pixelSize: Style.font.body
                    font.bold: true
                    elide: Text.ElideRight
                  }

                  Text {
                    width: parent.width
                    text: (modelData.count || 0) + " piese"
                    color: root.dim
                    font.family: root.fontFamily
                    font.pixelSize: Style.font.caption
                    elide: Text.ElideRight
                  }
                }

                Text {
                  id: countPlText
                  text: ""
                  width: 1
                }

                PanelActionButton {
                  id: plItemDelBtn
                  visible: !modelData.isFavorites
                  iconText: "󰅖"
                  tooltipText: "Șterge playlist-ul"
                  size: Style.space(22)
                  anchors.verticalCenter: parent.verticalCenter
                  onClicked: root.deletePlaylist(modelData)
                }
              }
            }
          }
        }
      }

      // TAB 4: OFFLINE
      Column {
        visible: root.activeTab === "offline"
        width: parent.width
        spacing: Style.space(8)

        Row {
          width: parent.width - Style.space(28)
          spacing: Style.space(6)

          Text {
            text: "DESCĂRCĂRI OFFLINE (" + root.downloads.length + ")"
            color: root.dim
            font.family: root.fontFamily
            font.pixelSize: Style.font.caption
            font.bold: true
            anchors.verticalCenter: parent.verticalCenter
          }

          Item {
            width: parent.width - x - offShuffleBtn.width - offPlayAllBtn.width - Style.space(12)
            height: 1
          }

          PanelActionButton {
            id: offShuffleBtn
            visible: root.downloads.length > 0
            iconText: "󰒝"
            tooltipText: "Amestecă offline"
            size: Style.space(22)
            anchors.verticalCenter: parent.verticalCenter
            onClicked: root.playAllOffline(true)
          }

          PanelActionButton {
            id: offPlayAllBtn
            visible: root.downloads.length > 0
            iconText: "󰐊"
            tooltipText: "Redă tot offline"
            size: Style.space(22)
            anchors.verticalCenter: parent.verticalCenter
            onClicked: root.playAllOffline(false)
          }
        }

        ListView {
          id: dlList
          width: parent.width - Style.space(28)
          height: Math.min(Style.space(190), Math.max(Style.space(48), count * Style.space(46)))
          clip: true
          model: root.downloads

          delegate: Rectangle {
            width: dlList.width
            height: Style.space(44)
            radius: Style.cornerRadius
            color: dlMouse.containsMouse ? Qt.rgba(root.foreground.r, root.foreground.g, root.foreground.b, 0.08) : "transparent"

            MouseArea {
              id: dlMouse
              anchors.fill: parent
              hoverEnabled: true
              cursorShape: Qt.PointingHandCursor
              onClicked: root.playTrack(modelData)
            }

            Row {
              anchors.fill: parent
              anchors.leftMargin: Style.space(8)
              anchors.rightMargin: Style.space(8)
              spacing: Style.space(6)

              Text {
                text: "󰇚"
                color: root.accent
                font.family: root.fontFamily
                font.pixelSize: Style.font.body
                anchors.verticalCenter: parent.verticalCenter
              }

              Column {
                width: parent.width - dlDelBtn.width - dlPlBtn.width - dlQBtn.width - timeTextDl.width - Style.space(38)
                anchors.verticalCenter: parent.verticalCenter
                spacing: Style.space(2)

                Text {
                  width: parent.width
                  text: modelData.title || ""
                  textFormat: Text.PlainText
                  color: root.foreground
                  font.family: root.fontFamily
                  font.pixelSize: Style.font.body
                  elide: Text.ElideRight
                }

                Text {
                  width: parent.width
                  text: modelData.artist || ""
                  textFormat: Text.PlainText
                  color: root.dim
                  font.family: root.fontFamily
                  font.pixelSize: Style.font.caption
                  elide: Text.ElideRight
                }
              }

              Text {
                id: timeTextDl
                text: modelData.duration || ""
                color: root.muted
                font.family: root.fontFamily
                font.pixelSize: Style.font.caption
                anchors.verticalCenter: parent.verticalCenter
              }

              PanelActionButton {
                id: dlPlBtn
                iconText: "󱍙"
                tooltipText: "Adaugă în playlist"
                size: Style.space(22)
                anchors.verticalCenter: parent.verticalCenter
                onClicked: root.promptAddToPlaylist(modelData)
              }

              PanelActionButton {
                id: dlQBtn
                iconText: "󰐍"
                tooltipText: "Urmează în coadă"
                size: Style.space(22)
                anchors.verticalCenter: parent.verticalCenter
                onClicked: root.queueTrack(modelData)
              }

              PanelActionButton {
                id: dlDelBtn
                iconText: "󰅖"
                tooltipText: "Șterge fișierul offline"
                size: Style.space(22)
                anchors.verticalCenter: parent.verticalCenter
                onClicked: root.deleteDownload(modelData.id)
              }
            }
          }
        }

        Text {
          visible: root.downloads.length === 0
          text: root.isDownloading ? "Se descarcă piese pentru redare offline..." : "Nicio descărcare offline încă. Apasă 󰇚 pe orice piesă pentru a descărca."
          color: root.muted
          font.family: root.fontFamily
          font.pixelSize: Style.font.caption
          horizontalAlignment: Text.AlignHCenter
          width: parent.width - Style.space(28)
        }
      }

      // Minimal Shortcuts Hint Bar
      PanelSeparator {
        width: parent.width - Style.space(28)
      }

      Row {
        width: parent.width - Style.space(28)
        spacing: Style.space(12)
        anchors.horizontalCenter: parent.horizontalCenter

        Text {
          text: "↵ Redă"
          color: root.muted
          font.family: root.fontFamily
          font.pixelSize: Style.font.caption * 0.9
        }

        Text {
          text: "↑/↓ Navigare"
          color: root.muted
          font.family: root.fontFamily
          font.pixelSize: Style.font.caption * 0.9
        }

        Text {
          text: "󰍉 Enter pentru găsire"
          color: root.muted
          font.family: root.fontFamily
          font.pixelSize: Style.font.caption * 0.9
        }

        Text {
          text: "Esc Închide"
          color: root.muted
          font.family: root.fontFamily
          font.pixelSize: Style.font.caption * 0.9
        }
      }
    }

    // Modal Overlay: Add Track to Playlist Picker
    Rectangle {
      id: addToPlaylistOverlay
      visible: root.showAddToPlaylistModal && root.trackToAddToPlaylist !== null
      anchors.fill: parent
      color: Qt.rgba(0, 0, 0, 0.72)
      radius: Style.cornerRadius
      z: 100

      MouseArea {
        anchors.fill: parent
        onClicked: {
          root.showAddToPlaylistModal = false
          root.trackToAddToPlaylist = null
        }
      }

      Rectangle {
        width: parent.width - Style.space(48)
        height: Math.min(Style.space(260), Style.space(90) + root.playlists.length * Style.space(40))
        anchors.centerIn: parent
        radius: Style.cornerRadius
        color: "#161b26"
        border.color: Qt.rgba(root.foreground.r, root.foreground.g, root.foreground.b, 0.18)
        border.width: 1

        MouseArea {
          anchors.fill: parent
        }

        Column {
          anchors.fill: parent
          anchors.margins: Style.space(12)
          spacing: Style.space(8)

          Row {
            width: parent.width
            Text {
              width: parent.width - closePlModalBtn.width
              text: "Adaugă în playlist"
              color: root.foreground
              font.family: root.fontFamily
              font.pixelSize: Style.font.body
              font.bold: true
              elide: Text.ElideRight
            }
            PanelActionButton {
              id: closePlModalBtn
              iconText: "󰅖"
              tooltipText: "Închide"
              size: Style.space(20)
              onClicked: {
                root.showAddToPlaylistModal = false
                root.trackToAddToPlaylist = null
              }
            }
          }

          Text {
            width: parent.width
            text: root.trackToAddToPlaylist ? (root.trackToAddToPlaylist.title || "") : ""
            textFormat: Text.PlainText
            color: root.dim
            font.family: root.fontFamily
            font.pixelSize: Style.font.caption
            elide: Text.ElideRight
          }

          ListView {
            width: parent.width
            height: parent.height - Style.space(56)
            clip: true
            model: root.playlists

            delegate: Rectangle {
              width: parent.width
              height: Style.space(34)
              radius: Style.cornerRadius
              color: plModalItemMouse.containsMouse ? Qt.rgba(root.foreground.r, root.foreground.g, root.foreground.b, 0.1) : "transparent"

              Row {
                anchors.fill: parent
                anchors.leftMargin: Style.space(8)
                anchors.rightMargin: Style.space(8)
                spacing: Style.space(8)

                Text {
                  text: modelData.icon || "󱍙"
                  color: modelData.isFavorites ? root.accent : root.foreground
                  font.family: root.fontFamily
                  font.pixelSize: Style.font.caption
                  anchors.verticalCenter: parent.verticalCenter
                }

                Text {
                  width: parent.width - countPlModalText.width - Style.space(32)
                  text: modelData.name || ""
                  textFormat: Text.PlainText
                  color: root.foreground
                  font.family: root.fontFamily
                  font.pixelSize: Style.font.body
                  elide: Text.ElideRight
                  anchors.verticalCenter: parent.verticalCenter
                }

                Text {
                  id: countPlModalText
                  text: (modelData.count || 0) + " tracks"
                  color: root.muted
                  font.family: root.fontFamily
                  font.pixelSize: Style.font.caption
                  anchors.verticalCenter: parent.verticalCenter
                }
              }

              MouseArea {
                id: plModalItemMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                  root.addTrackToPlaylist(modelData.id, root.trackToAddToPlaylist)
                }
              }
            }
          }
        }
      }
    }
  }

  Component.onCompleted: {
    root.refreshStatus()
    root.refreshFavorites()
    root.refreshPlaylists()
    root.refreshDownloads()
    root.refreshPrefs()
  }
}
