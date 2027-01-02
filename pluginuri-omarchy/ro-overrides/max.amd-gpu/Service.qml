import QtQuick
import Quickshell
import Quickshell.Io
import "lib"
import "lib/Metrics.js" as Metrics

Item {
  id: root
  property var shell: null
  property var manifest: null
  property var devices: []
  property var readings: ({})
  property var systemMemory: null
  property string lastError: ""
  property var consumers: []
  property int discoveryRuns: 0
  property int sampleCount: 0
  property bool sampling: false
  property double lastTick: 0
  property bool rediscoveryPending: false
  readonly property bool hasConsumers: consumers.length > 0
  readonly property int intervalMs: {
    var seconds = 300
    for (var i = 0; i < consumers.length; i++) {
      var consumer = consumers[i]
      seconds = Math.min(seconds, consumer.open ? consumer.options.detailsRefreshIntervalSec : consumer.options.refreshIntervalSec)
    }
    return seconds * 1000
  }

  function attach(owner, options, open) {
    var next = consumers.filter(function(c) { return c.owner !== owner })
    next.push({owner: owner, options: Metrics.settings(options), open: !!open})
    consumers = next
    if (devices.length) sample()
  }

  function detach(owner) {
    consumers = consumers.filter(function(c) { return c.owner !== owner })
  }

  function rediscover() {
    if (!hasConsumers) return
    if (discovery.running || sampling) {
      rediscoveryPending = true
      return
    }
    rediscoveryPending = false
    discoveryRuns++
    discovery.running = true
  }

  function publish(id, sample) {
    var next = Object.assign({}, readings)
    next[id] = sample
    readings = next
  }

  function sample() {
    if (!hasConsumers || sampling || discovery.running) return
    var now = Date.now()
    // Timers resume after sleep. Rediscover once after a large wall-clock gap.
    if (lastTick && now - lastTick > Math.max(30000, intervalMs * 3)) {
      lastTick = now
      rediscover()
      return
    }
    lastTick = now
    var selected = []
    for (var i = 0; i < consumers.length; i++) {
      var device = Metrics.selectDevice(devices, consumers[i].options.deviceId)
      if (device && !selected.some(function(d) { return d.id === device.id })) selected.push(device)
    }
    sampling = true
    // One system snapshot per pass, shared by every GPU and monitor. This
    // passive /proc read is independent of GPU availability and runtime power.
    sampleMemory(function() { sampleDevice(selected, 0) })
  }

  function sampleMemory(done) {
    reader.read("/proc/meminfo", function(ok, value, error) {
      if (hasConsumers) {
        var values = ok ? Metrics.systemMemory(value) : null
        var previous = systemMemory
        systemMemory = {state: values ? "active" : error === "Permission denied" ? "denied" : "unavailable",
          values: values || (previous ? previous.values : {}),
          stale: !values && !!(previous && previous.timestamp),
          timestamp: values ? Date.now() : previous ? previous.timestamp : 0,
          error: values ? "" : error || "MemTotal sau MemAvailable invalid în /proc/meminfo"}
      }
      done()
    })
  }

  function sampleDevice(selected, index) {
    if (!hasConsumers || index >= selected.length) {
      sampling = false
      sampleCount++
      if (rediscoveryPending) Qt.callLater(rediscover)
      return
    }
    var device = selected[index]
    var previous = readings[device.id]
    reader.read(device.runtimePath, function(ok, value, error) {
      var runtime = ok ? value.trim() : ""
      var state = !ok ? (error === "Permission denied" ? "denied" : error === "File not found" ? "disconnected" : "unavailable")
        : runtime === "suspended" || runtime === "suspending" || runtime === "resuming" ? "sleeping"
        : runtime === "active" || runtime === "unsupported" ? "active" : "unknown"
      if (state !== "active") {
        publish(device.id, {state: state, runtime: runtime, stale: !!previous, timestamp: previous ? previous.timestamp : 0,
          values: previous ? previous.values : {}, errors: {}, error: error || ""})
        sampleDevice(selected, index + 1)
        return
      }
      sampleMetrics(device, 0, {}, {}, function(values, errors, stoppedState) {
        if (!hasConsumers) { sampleDevice(selected, selected.length); return }
        var valid = Object.keys(values).some(function(key) { return values[key] !== null })
        var denied = Object.keys(errors).some(function(key) { return errors[key] === "Permission denied" })
        var state = stoppedState || (valid ? "active" : denied ? "denied" : "unavailable")
        publish(device.id, {state: state, runtime: runtime, stale: state !== "active" && !!previous,
          timestamp: state === "active" ? Date.now() : previous ? previous.timestamp : 0,
          values: state === "active" ? values : previous ? previous.values : {}, errors: errors, error: ""})
        sampleDevice(selected, index + 1)
      })
    })
  }

  function sampleMetrics(device, index, values, errors, done) {
    if (!hasConsumers || index >= device.metrics.length) {
      done(values, errors, "")
      return
    }
    var metric = device.metrics[index]
    // Recheck the passive power status before EVERY live counter. A device
    // may suspend between reads; fail closed if that check fails.
    reader.read(device.runtimePath, function(ok, value, error) {
      var runtime = value.trim()
      if (!hasConsumers) { done(values, errors, "unavailable"); return }
      if (!ok || (runtime !== "active" && runtime !== "unsupported")) {
        errors[metric.key] = error || "GPU nu mai este activ"
        values[metric.key] = null
        var state = !ok ? (error === "Permission denied" ? "denied" : error === "File not found" ? "disconnected" : "unavailable")
          : runtime === "suspended" || runtime === "suspending" || runtime === "resuming" ? "sleeping" : "unknown"
        done(values, errors, state)
        return
      }
      reader.read(metric.path, function(ok, value, error) {
        var parsed = ok ? Metrics.number(value, metric.unit) : null
        values[metric.key] = parsed
        if (parsed === null) errors[metric.key] = error || "Citire invalidă"
        sampleMetrics(device, index + 1, values, errors, done)
      })
    })
  }

  function openPanel() {
    if (consumers.length && consumers[0].owner) consumers[0].owner.open()
  }

  function closePanels() {
    for (var i = 0; i < consumers.length; i++) if (consumers[i].owner) consumers[i].owner.close()
  }

  function statusJson() {
    return JSON.stringify({devices: devices, readings: readings, systemMemory: systemMemory, error: lastError, consumers: consumers.length,
      openPanels: consumers.filter(function(c) { return c.open }).length,
      intervalMs: intervalMs, sampling: sampling, samples: sampleCount, discoveryRuns: discoveryRuns, fileReads: reader.readCount})
  }

  onHasConsumersChanged: {
    if (hasConsumers) Qt.callLater(rediscover)
    else {
      discoverTimeout.stop()
      eventDebounce.stop()
      discovery.running = false
      lastTick = 0
    }
  }

  SysfsReader { id: reader }

  Timer {
    interval: root.intervalMs
    repeat: true
    running: root.hasConsumers
    onTriggered: root.sample()
  }

  Timer {
    id: eventDebounce
    interval: 500
    onTriggered: root.rediscover()
  }

  Timer {
    id: discoverTimeout
    interval: 5000
    onTriggered: {
      root.lastError = "Descoperirea GPU a expirat. Reîncarcă pentru a reîncerca."
      discovery.running = false
    }
  }

  Process {
    id: discovery
    command: ["python3", decodeURIComponent(String(Qt.resolvedUrl("lib/discover.py")).replace(/^file:\/\//, ""))]
    stdout: StdioCollector { id: discoveryOutput }
    onStarted: discoverTimeout.restart()
    onExited: function(exitCode, exitStatus) {
      discoverTimeout.stop()
      if (!root.hasConsumers) return
      try {
        var result = JSON.parse(discoveryOutput.text)
        if (exitCode !== 0 || result.error) throw new Error(result.error || "Discovery failed")
        root.devices = result.devices
        root.lastError = ""
      } catch (error) {
        root.lastError = "Descoperirea GPU a eșuat. Verifică Python 3 și accesul DRM, apoi reîncarcă."
      }
      root.lastTick = Date.now()
      if (root.rediscoveryPending) Qt.callLater(root.rediscover)
      else Qt.callLater(root.sample)
    }
  }

  // One persistent event subscription; GPU counters have no push interface.
  Process {
    command: ["udevadm", "monitor", "--udev", "--subsystem-match=drm"]
    running: root.hasConsumers
    stdout: SplitParser {
      onRead: function(data) { if (data.indexOf("/drm/") !== -1) eventDebounce.restart() }
    }
  }

  IpcHandler {
    target: "max.amd-gpu"
    function status(): string { return root.statusJson() }
    function refresh(): void { root.rediscover() }
    function open(): void { root.openPanel() }
    function close(): void { root.closePanels() }
  }
}
