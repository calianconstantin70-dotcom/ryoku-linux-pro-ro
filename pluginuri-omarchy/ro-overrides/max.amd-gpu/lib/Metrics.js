// Pure functions shared by QML and the offline Node validation suite.
function bounded(value, fallback, low, high) {
  if (typeof value !== "number" || !isFinite(value)) return fallback
  return Math.max(low, Math.min(high, Math.round(value)))
}

function settings(input) {
  var source = input || {}
  var metric = ["utilization", "temperature", "memory", "power"].indexOf(source.labelMetric) >= 0 ? source.labelMetric : "temperature"
  return {
    deviceId: typeof source.deviceId === "string" && source.deviceId.trim() ? source.deviceId.trim() : "auto",
    labelMetric: metric,
    refreshIntervalSec: bounded(source.refreshIntervalSec, 5, 2, 300),
    detailsRefreshIntervalSec: bounded(source.detailsRefreshIntervalSec, 2, 1, 300),
    showLabel: typeof source.showLabel === "boolean" ? source.showLabel : true
  }
}

function selectDevice(devices, id) {
  if (!devices || !devices.length) return null
  if (!id || id === "auto") return devices[0]
  for (var i = 0; i < devices.length; i++) if (devices[i].id === id) return devices[i]
  return null
}

function number(text, unit) {
  var raw = String(text).trim()
  if (!/^-?\d+(?:\.\d+)?$/.test(raw)) return null
  var value = Number(raw)
  if (!isFinite(value)) return null
  if (unit !== "mC" && value < 0) return null
  if (unit === "%" && value > 100) return null
  if (unit === "mC") return value / 1000
  if (unit === "uW") return value / 1000000
  if (unit === "Hz") return value / 1000000
  return value
}

function bytes(value) {
  if (value === null || value === undefined || !isFinite(value) || value < 0) return "—"
  if (value < 1024) return Math.round(value) + " B"
  var units = ["KiB", "MiB", "GiB", "TiB"]
  var scaled = value / 1024
  var index = 0
  while (scaled >= 1024 && index < units.length - 1) { scaled /= 1024; index++ }
  return scaled.toFixed(scaled < 10 ? 1 : 0) + " " + units[index]
}

function format(value, unit) {
  if (value === null || value === undefined) return "—"
  if (unit === "bytes") return bytes(value)
  if (unit === "mC") return value.toFixed(1) + " °C"
  if (unit === "uW") return value.toFixed(1) + " W"
  if (unit === "RPM") return Math.round(value) + " RPM"
  if (unit === "Hz") return Math.round(value) + " MHz"
  return Math.round(value) + " %"
}

function memory(used, total) {
  if (used === null || used === undefined) return "—"
  if (!(total > 0)) return bytes(used)
  return bytes(used) + " / " + bytes(total) + (used <= total ? " (" + Math.round(used / total * 100) + "%)" : "")
}

// Linux reports these kB fields in units of 1024 bytes. MemAvailable includes
// reclaimable memory; MemFree alone would count useful caches as consumed RAM.
// GPU driver pools overlap the system budget on APUs and are never added here.
function systemMemory(text) {
  var fields = {}
  var lines = String(text).split(/\r?\n/)
  for (var i = 0; i < lines.length; i++) {
    if (!/^(MemTotal|MemAvailable):/.test(lines[i])) continue
    var match = /^(MemTotal|MemAvailable):\s+(\d+)\s+kB\s*$/.exec(lines[i])
    if (!match || fields[match[1]] !== undefined) return null
    var value = Number(match[2]) * 1024
    if (!isFinite(value) || value > 9007199254740991) return null
    fields[match[1]] = value
  }
  var total = fields.MemTotal
  var available = fields.MemAvailable
  if (!(total > 0) || available === undefined || available > total) return null
  return {total: total, available: available, used: total - available}
}

function systemMemoryMeter(sample) {
  var values = sample ? sample.values || {} : {}
  var known = typeof values.used === "number" && typeof values.total === "number" && values.total > 0
  var live = !!sample && sample.state === "active"
  var stale = !!sample && !!sample.stale
  return {key: "systemRam", label: "RAM SISTEM", value: known
      ? (values.used / 1073741824).toFixed(1) + " / " + (values.total / 1073741824).toFixed(1) + " GiB" : "—",
    fraction: live && known ? ratio(values.used, values.total) : null,
    trackText: stale ? "VECHI" : sample ? "INDISPONIBIL" : "SE AȘTEAPTĂ",
    unavailable: !known, stale: stale,
    hint: "Utilizare estimată a memoriei RAM a sistemului (total minus disponibil)."
      + (known ? " " + bytes(values.available) + " disponibil fără swap." : "")
      + " CPU și GPU împart acest buget pe APU-uri."
      + (sample && sample.error ? " " + sample.error : ""), primary: true}
}

function barLabel(sample, preferred) {
  if (!sample) return "—"
  if (sample.state === "sleeping") return "zzz"
  if (sample.state !== "active") return "!"
  var values = sample.values || {}
  var order = [preferred, "utilization", "temperature", "memory", "power"]
  for (var i = 0; i < order.length; i++) {
    var key = order[i]
    if (key === "memory" && values.vramUsed !== null && values.vramUsed !== undefined) return bytes(values.vramUsed)
    if (key === "utilization" && values[key] !== null && values[key] !== undefined) return Math.round(values[key]) + "%"
    if (key === "temperature" && values[key] !== null && values[key] !== undefined) return Math.round(values[key]) + "°"
    if (key === "power" && values[key] !== null && values[key] !== undefined) return values[key].toFixed(1) + "W"
  }
  return "—"
}

function stateLabel(state) {
  var labels = {active: "Activ", sleeping: "În repaus · citiri oprite", unavailable: "Citiri indisponibile", disconnected: "Dispozitiv deconectat", denied: "Permisiune refuzată", unknown: "Stare alimentare necunoscută · citiri oprite", loading: "Se citește GPU…"}
  return labels[state] || "Se așteaptă citirile"
}

function rows(device, sample) {
  if (!device || !sample) return []
  var values = sample.values || {}
  var errors = sample.errors || {}
  var result = []
  for (var i = 0; i < device.metrics.length; i++) {
    var metric = device.metrics[i]
    if (["vramTotal", "gttTotal", "powerLimit", "clock"].indexOf(metric.key) !== -1) continue
    var value = metric.key === "vramUsed" ? memory(values.vramUsed, values.vramTotal)
      : metric.key === "gttUsed" ? memory(values.gttUsed, values.gttTotal)
      : format(values[metric.key], metric.unit)
    result.push({label: metric.label, value: value, unavailable: values[metric.key] === null || values[metric.key] === undefined, detail: errors[metric.key] || ""})
  }
  return result
}

function ratio(value, total) {
  if (typeof value !== "number" || !isFinite(value) || typeof total !== "number" || !isFinite(total) || total <= 0) return null
  return Math.max(0, Math.min(1, value / total))
}

function deviceTitle(device) {
  if (!device) return "AMD GPU"
  var name = String(device.name || "").split(" [")[0].trim()
  if (!name) return "AMD GPU"
  if (/Ellesmere/i.test(name) || (/RX 470/i.test(name) && /580X/i.test(name))) return "AMD Radeon Pro 580X"
  return /^(AMD|Radeon)\b/i.test(name) ? name : "AMD · " + name
}

function summary(sample) {
  if (!sample || sample.state !== "active") return stateLabel(sample ? sample.state : "loading").toUpperCase()
  var values = sample.values || {}
  var parts = []
  if (typeof values.utilization === "number") parts.push(Math.round(values.utilization) + "% UTILIZARE")
  if (typeof values.temperature === "number") parts.push(Math.round(values.temperature) + "°C")
  if (typeof values.clock === "number") parts.push(Math.round(values.clock) + " MHz")
  return parts.length ? parts.join(" · ") : "ACTIV"
}

function meterKeys(device, primary) {
  if (!device) return []
  var main = ["utilization", "vramUsed", "temperature", "power"]
  var keys = device.metrics.map(function(m) { return m.key }).filter(function(key) {
    if (["vramTotal", "gttTotal", "powerLimit", "clock"].indexOf(key) !== -1) return false
    return (main.indexOf(key) !== -1) === primary
  })
  if (primary) keys.sort(function(a, b) { return main.indexOf(a) - main.indexOf(b) })
  return keys
}

function meterReading(readings, key) {
  for (var i = 0; i < readings.length; i++) if (readings[i].key === key) return readings[i]
  return {key: key, label: key.toUpperCase(), value: "—", fraction: null, trackText: "SE AȘTEAPTĂ",
    unavailable: true, stale: false, hint: "Se așteaptă citirile"}
}

// Ratios are meaningful only when a denominator is known. A missing power
// cap remains null, so the view never fabricates a percentage for an APU.
function meters(device, sample) {
  if (!device || !sample) return []
  var values = sample.values || {}
  var readings = rows(device, sample)
  var result = []
  var labels = {utilization: "UTILIZARE", vramUsed: "VRAM DRIVER", temperature: "TEMPERATURĂ", power: "PUTERE SOC", gttUsed: "MEMORIE PARTAJATĂ (GTT)", fan: "VENTILATOR"}
  var keys = device.metrics.filter(function(m) { return ["vramTotal", "gttTotal", "powerLimit", "clock"].indexOf(m.key) === -1 })
  for (var i = 0; i < keys.length; i++) {
    var key = keys[i].key
    var row = readings[i]
    var fraction = null
    var hint = keys[i].label
    var trackText = row.unavailable ? "INDISPONIBIL" : "CITIRE SENZOR"
    var total = key === "vramUsed" ? values.vramTotal : key === "gttUsed" ? values.gttTotal : null
    var value = row.value
    if (key === "utilization") fraction = ratio(values[key], 100)
    if (key.indexOf("temperature") === 0) {
      fraction = ratio(values[key], 100)
      hint += " · scală vizuală 0–100 °C"
    }
    if (key === "vramUsed" || key === "gttUsed") {
      fraction = ratio(values[key], total)
      if (!row.unavailable && typeof total === "number" && total > 0) {
        var smallPool = total < 1073741824
        var scale = smallPool ? 1048576 : 1073741824
        var digits = smallPool ? 0 : 1
        value = (values[key] / scale).toFixed(digits) + " / " + (total / scale).toFixed(digits) + (smallPool ? " MiB" : " GiB")
      }
      if (fraction === null && !row.unavailable) trackText = "CAPACITATE INDISPONIBILĂ"
    }
    if (key === "power") {
      fraction = ratio(values.power, values.powerLimit)
      if (!row.unavailable && typeof values.powerLimit === "number" && values.powerLimit > 0) {
        value = values.power.toFixed(1) + " / " + values.powerLimit.toFixed(0) + " W"
      } else if (!row.unavailable) trackText = "LIMITĂ PUTERE INDISPONIBILĂ"
    }
    result.push({key: key, label: labels[key] || keys[i].label.toUpperCase(), value: value,
      fraction: row.unavailable ? null : fraction, trackText: trackText,
      unavailable: row.unavailable, stale: !!sample.stale || sample.state !== "active",
      hint: hint + (row.detail ? " · " + row.detail : ""),
      primary: ["utilization", "vramUsed", "temperature", "power"].indexOf(key) !== -1})
  }
  var order = ["utilization", "vramUsed", "temperature", "power", "gttUsed", "fan"]
  result.sort(function(a, b) {
    var ai = order.indexOf(a.key), bi = order.indexOf(b.key)
    return (ai < 0 ? 100 : ai) - (bi < 0 ? 100 : bi)
  })
  return result
}
