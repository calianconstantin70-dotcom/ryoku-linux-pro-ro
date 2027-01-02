// weather.json holds {"name": ..., "latitude": ..., "longitude": ...} (see
// omarchy-weather-location, which owns the format). Missing, blank, or
// unparseable means the location is auto-detected from the IP address.
function parseLocationFile(raw) {
  var unset = { name: "", latitude: null, longitude: null }
  try {
    var data = JSON.parse(String(raw || ""))
    if (!data || typeof data !== "object") return unset

    var latitude = parseFloat(data.latitude)
    var longitude = parseFloat(data.longitude)
    var hasCoordinates = !isNaN(latitude) && !isNaN(longitude)
    return {
      name: typeof data.name === "string" ? data.name.replace(/^\s+|\s+$/g, "") : "",
      latitude: hasCoordinates ? latitude : null,
      longitude: hasCoordinates ? longitude : null
    }
  } catch (e) {
    return unset
  }
}

// wttr.in path segment for a configured location: exact coordinates when
// both are present, the URL-encoded name as a fallback (hand-edited
// weather.loc files may only carry a name), empty for IP auto-detect.
function wttrLocationQuery(location, latitude, longitude) {
  var lat = parseFloat(String(latitude))
  var lon = parseFloat(String(longitude))
  if (!isNaN(lat) && !isNaN(lon)) return lat + "," + lon

  var name = String(location || "").replace(/^\s+|\s+$/g, "")
  return name === "" ? "" : encodeURIComponent(name)
}

// Open-Meteo geocoding response → suggestion rows for the location picker.
function parseGeocodingResults(raw) {
  try {
    var data = JSON.parse(String(raw || "{}"))
    var results = data.results
    if (!results || !results.length) return []

    var out = []
    for (var i = 0; i < results.length; i++) {
      var r = results[i]
      if (!r || !r.name || r.latitude === undefined || r.longitude === undefined) continue
      var region = [r.admin1, r.country].filter(function(part) { return !!part }).join(", ")
      out.push({
        name: String(r.name),
        description: region,
        latitude: r.latitude,
        longitude: r.longitude
      })
    }
    return out
  } catch (e) {
    return []
  }
}

function locationCommit(text, suggestions, selectedIndex) {
  var name = String(text || "").replace(/^\s+|\s+$/g, "")
  if (name === "") return { name: "", latitude: null, longitude: null }

  var choices = suggestions || []
  var index = Math.max(0, Math.min(parseInt(selectedIndex, 10) || 0, choices.length - 1))
  var suggestion = choices[index]
  if (suggestion) return suggestion

  return { name: name, latitude: null, longitude: null }
}

function isFutureForecastDate(dateString, todayString) {
  if (!dateString) return false
  return String(dateString).slice(0, 10) > String(todayString || "")
}

function roundedTemp(value) {
  if (value === undefined || value === null || value === "") return ""
  var n = parseFloat(String(value))
  return isNaN(n) ? "" : String(Math.round(n))
}

function celsiusToFahrenheit(value) {
  if (value === undefined || value === null || value === "") return ""
  var n = parseFloat(String(value))
  return isNaN(n) ? "" : (n * 9 / 5) + 32
}

function formatTemp(value, useImperial) {
  if (value === undefined || value === null || value === "") return ""
  return value + "°" + (useImperial ? "F" : "C")
}

function normalizedUnit(value) {
  return String(value || "").replace(/^\s+|\s+$/g, "").toLowerCase()
}

function localeUsesImperial(localeName) {
  var name = String(localeName || "").replace(".", "_")
  return /^en[_-]US($|[_.-])/.test(name) || /^en[_-]LR($|[_.-])/.test(name) || /^my($|[_.-])/.test(name)
}

function countryUsesImperial(countryName) {
  var country = String(countryName || "")
    .replace(/^\s+|\s+$/g, "")
    .replace(/[._-]+/g, " ")
    .toLowerCase()
  if (!country) return null
  if (country === "us" || country === "usa" || country === "united states" || country === "united states of america") return true
  if (country === "liberia" || country === "myanmar" || country === "burma") return true
  return false
}

function shouldUseImperial(unitOverride, localeName, countryName) {
  var unit = normalizedUnit(unitOverride)
  if (unit === "imperial") return true
  if (unit === "metric") return false

  var countryPreference = countryUsesImperial(countryName)
  if (countryPreference !== null) return countryPreference

  return localeUsesImperial(localeName)
}

function dayName(dateString, formatter) {
  if (!dateString) return ""
  var d = new Date(dateString + "T12:00:00")
  if (isNaN(d.getTime())) return ""
  if (formatter) return formatter(d)
  return ["Duminică", "Luni", "Marți", "Miercuri", "Joi", "Vineri", "Sâmbătă"][d.getDay()]
}

function openMeteoForecastDays(dailyForecastReport, todayString) {
  var daily = dailyForecastReport && dailyForecastReport.daily ? dailyForecastReport.daily : null
  if (!daily || !daily.time) return []

  var result = []
  for (var i = 0; i < daily.time.length && result.length < 5; ++i) {
    var date = daily.time[i]
    if (!isFutureForecastDate(date, todayString)) continue

    var maxC = daily.temperature_2m_max ? daily.temperature_2m_max[i] : ""
    var minC = daily.temperature_2m_min ? daily.temperature_2m_min[i] : ""
    result.push({
      date: date,
      maxtempC: roundedTemp(maxC),
      mintempC: roundedTemp(minC),
      maxtempF: roundedTemp(celsiusToFahrenheit(maxC)),
      mintempF: roundedTemp(celsiusToFahrenheit(minC)),
      openMeteoWeatherCode: daily.weather_code ? daily.weather_code[i] : null
    })
  }
  return result
}

// Open-Meteo bundles current conditions with the daily forecast request and
// answers far faster than wttr.in. Normalize them to wttr's
// current_condition shape so the panel can use either source
// interchangeably. Open-Meteo reports metric (°C, km/h).
function openMeteoCurrentCondition(dailyForecastReport) {
  var current = dailyForecastReport && dailyForecastReport.current ? dailyForecastReport.current : null
  if (!current || current.temperature_2m === undefined || current.temperature_2m === null) return null
  return {
    temp_C: roundedTemp(current.temperature_2m),
    temp_F: roundedTemp(celsiusToFahrenheit(current.temperature_2m)),
    FeelsLikeC: roundedTemp(current.apparent_temperature),
    FeelsLikeF: roundedTemp(celsiusToFahrenheit(current.apparent_temperature)),
    windspeedKmph: roundedTemp(current.wind_speed_10m),
    windspeedMiles: roundedTemp(current.wind_speed_10m * 0.621371),
    humidity: roundedTemp(current.relative_humidity_2m),
    openMeteoWeatherCode: current.weather_code,
    isDay: current.is_day
  }
}

function currentIcon(current, fallback) {
  if (!current) return fallback || ""
  if (current.openMeteoWeatherCode !== undefined && current.openMeteoWeatherCode !== null)
    return iconForOpenMeteoCode(current.openMeteoWeatherCode, Number(current.isDay) === 0)
  if (current.weatherCode !== undefined && current.weatherCode !== null)
    return iconForCode(current.weatherCode, false)
  return fallback || ""
}

// wttr.in has no day/night flag. Use its icon only to fill an empty initial
// state, never to replace a day/night-aware icon resolved by Open-Meteo.
function provisionalCurrentIcon(current, resolvedIcon) {
  return resolvedIcon || currentIcon(current, "")
}

function weatherResponseCompletesSave(hasConfiguredCoordinates, source) {
  return hasConfiguredCoordinates ? source === "open-meteo" : source === "wttr"
}

function wttrNextForecastDays(report, todayString) {
  var days = report && report.weather ? report.weather : []
  var result = []
  for (var i = 0; i < days.length && result.length < 5; ++i) {
    if (isFutureForecastDate(days[i].date, todayString)) result.push(days[i])
  }
  return result
}

function buildForecastDays(report, dailyForecastReport, todayString) {
  var days = openMeteoForecastDays(dailyForecastReport, todayString)
  return days.length > 0 ? days : wttrNextForecastDays(report, todayString)
}

function bareTempForDay(day, kind, useImperial) {
  if (!day) return ""
  var v = useImperial
    ? (kind === "max" ? day.maxtempF : day.mintempF)
    : (kind === "max" ? day.maxtempC : day.mintempC)
  if (v === undefined || v === null || v === "") return ""
  return v + "°"
}

function dayIcon(day) {
  if (!day) return ""
  if (day.openMeteoWeatherCode !== undefined && day.openMeteoWeatherCode !== null)
    return iconForOpenMeteoCode(day.openMeteoWeatherCode)
  if (!day.hourly || day.hourly.length === 0) return ""

  var best = day.hourly[0]
  var bestDist = 9999
  for (var i = 0; i < day.hourly.length; ++i) {
    var t = parseInt(String(day.hourly[i].time || "0"), 10)
    var dist = Math.abs(t - 1200)
    if (dist < bestDist) {
      bestDist = dist
      best = day.hourly[i]
    }
  }
  return iconForCode(best.weatherCode, false)
}

function iconForOpenMeteoCode(code, night) {
  var c = parseInt(String(code || "0"), 10)
  if (c === 0) return iconForCode(113, night)
  if (c === 1 || c === 2) return iconForCode(116, night)
  if (c === 3) return iconForCode(119, night)
  if (c === 45 || c === 48) return iconForCode(143, night)
  if (c === 51 || c === 53 || c === 55 || c === 56 || c === 57 || c === 61) return iconForCode(266, night)
  if (c === 63 || c === 65 || c === 66 || c === 67 || c === 80 || c === 81 || c === 82) return iconForCode(308, night)
  if (c === 71 || c === 73 || c === 75 || c === 77 || c === 85 || c === 86) return iconForCode(338, night)
  if (c === 95 || c === 96 || c === 99) return iconForCode(389, night)
  return iconForCode(119, night)
}

function iconForCode(code, night) {
  var c = parseInt(String(code || "0"), 10)
  switch (c) {
    case 113: return night ? "" : ""
    case 116: return night ? "" : ""
    case 119: case 122: return ""
    case 143: case 248: case 260: return night ? "\ue346" : "\ue313"
    case 176: case 263: case 353: return night ? "" : ""
    case 179: case 227: case 230: case 323: case 326: case 368: return night ? "" : ""
    case 182: case 185: case 281: case 284: case 311: case 314:
    case 317: case 320: case 350: case 362: case 365: case 374: case 377: return ""
    case 200: case 386: case 389: case 392: case 395: return ""
    case 266: case 293: case 296: case 299: case 302: case 305: case 308: case 356: case 359: return ""
    case 329: case 332: case 335: case 338: case 371: return ""
    default: return ""
  }
}

if (typeof module !== "undefined") {
  module.exports = {
    parseLocationFile: parseLocationFile,
    wttrLocationQuery: wttrLocationQuery,
    parseGeocodingResults: parseGeocodingResults,
    locationCommit: locationCommit,
    isFutureForecastDate: isFutureForecastDate,
    roundedTemp: roundedTemp,
    celsiusToFahrenheit: celsiusToFahrenheit,
    formatTemp: formatTemp,
    normalizedUnit: normalizedUnit,
    localeUsesImperial: localeUsesImperial,
    countryUsesImperial: countryUsesImperial,
    shouldUseImperial: shouldUseImperial,
    dayName: dayName,
    openMeteoForecastDays: openMeteoForecastDays,
    openMeteoCurrentCondition: openMeteoCurrentCondition,
    currentIcon: currentIcon,
    provisionalCurrentIcon: provisionalCurrentIcon,
    weatherResponseCompletesSave: weatherResponseCompletesSave,
    wttrNextForecastDays: wttrNextForecastDays,
    buildForecastDays: buildForecastDays,
    bareTempForDay: bareTempForDay,
    dayIcon: dayIcon,
    iconForOpenMeteoCode: iconForOpenMeteoCode,
    iconForCode: iconForCode
  }
}

// API timestamps are wall time in the forecast location, not the desktop zone.
function localDate(report, now) {
  return new Date(now + Number(report && report.utc_offset_seconds || 0) * 1000).toISOString().slice(0, 10)
}
function numberOrNull(value) {
  return value === undefined || value === null || value === "" || !isFinite(Number(value)) ? null : Number(value)
}
function hourlyRows(report, now, imperial) {
  if (!report || !report.hourly || !report.hourly.time) return []
  var h = report.hourly, out = [], offset = Number(report.utc_offset_seconds || 0) * 1000
  var hour = Math.floor((now + offset) / 3600000) * 3600000
  for (var i = 0; i < h.time.length && out.length < 24; i++) {
    if (Date.parse(h.time[i] + "Z") < hour) continue
    var t = numberOrNull(h.temperature_2m && h.temperature_2m[i])
    var rain = numberOrNull(h.precipitation_probability && h.precipitation_probability[i])
    out.push({time: h.time[i].slice(11, 16), temp: t === null ? null : Math.round(imperial ? t * 9/5 + 32 : t), rain: rain === null ? null : Math.max(0, Math.min(100, Math.round(rain)))})
  }
  return out
}
function dailyValue(report, date, key) {
  var d = report && report.daily
  if (!d || !d.time || !d[key]) return null
  var i = d.time.indexOf(date)
  return i < 0 || d[key][i] === undefined ? null : d[key][i]
}
function compass(degrees, lang) {
  var n = numberOrNull(degrees)
  var names = lang === "ja" ? ["北","北東","東","南東","南","南西","西","北西"] : ["N","NE","E","SE","S","SW","W","NW"]
  return n === null ? "—" : names[Math.round(((n % 360 + 360) % 360) / 45) % 8]
}
if (typeof module !== "undefined") Object.assign(module.exports, {localDate, numberOrNull, hourlyRows, dailyValue, compass})

function conditionName(current, lang) {
  var ja = lang === "ja"
  if (!current) return ja ? "天気を取得中" : "SE AȘTEAPTĂ VREMEA"
  if (current.openMeteoWeatherCode === undefined)
    return !ja && current.weatherDesc && current.weatherDesc[0] ? String(current.weatherDesc[0].value).toUpperCase() : (ja ? "現在の天気" : "VREME CURENTĂ")
  var c = Number(current.openMeteoWeatherCode)
  var names = [
    [c === 0, "CER SENIN", "快晴"], [c === 1, "PREDOMINANT SENIN", "晴れ"], [c === 2, "PARȚIAL ÎNNORAT", "晴れ時々曇り"],
    [c === 3, "CER ACOPERIT", "曇り"], [c === 45 || c === 48, "CEAȚĂ", "霧"], [c >= 51 && c <= 57, "BURNIȚĂ", "霧雨"],
    [c >= 61 && c <= 67, "PLOAIE", "雨"], [c >= 71 && c <= 77, "NINSOARE", "雪"], [c >= 80 && c <= 82, "AVERSE DE PLOAIE", "にわか雨"],
    [c === 85 || c === 86, "AVERSE DE NINSOARE", "にわか雪"], [c >= 95 && c <= 99, "FURTUNĂ", "雷雨"]
  ]
  for (var i = 0; i < names.length; i++) if (names[i][0]) return ja ? names[i][2] : names[i][1]
  return ja ? "現在の天気" : "VREME CURENTĂ"
}
if (typeof module !== "undefined") module.exports.conditionName = conditionName

function displayMeasure(value, unit, factor) {
  var n = numberOrNull(value)
  return n === null ? "—" : (n * (factor || 1)).toFixed(1) + " " + unit
}
function daylightInfo(report, now, lang) {
  var ja = lang === "ja"
  var date = localDate(report, now)
  var rise = dailyValue(report, date, "sunrise"), set = dailyValue(report, date, "sunset")
  var a = rise ? Date.parse(rise + "Z") : NaN, b = set ? Date.parse(set + "Z") : NaN
  var localNow = now + Number(report && report.utc_offset_seconds || 0) * 1000
  if (!isFinite(a) || !isFinite(b) || b <= a) return {progress: null, duration: "—", status: ja ? "日の出・日の入り情報なし" : "Răsărit / apus indisponibil", rise: "—", set: "—"}
  var minutes = Math.round((b-a)/60000)
  var until = localNow < a ? a-localNow : localNow < b ? b-localNow : null
  var remaining = until === null ? "" : Math.ceil(until/60000)
  return {
    progress: Math.max(0, Math.min(1, (localNow-a)/(b-a))),
    duration: ja ? Math.floor(minutes/60) + "時間" + minutes%60 + "分" : Math.floor(minutes/60) + "h " + minutes%60 + "m",
    status: until === null ? (ja ? "本日の日の入りは過ぎました" : "Soarele a apus pentru azi")
      : ja ? (localNow < a ? "日の出まで" : "日の入りまで") + Math.floor(remaining/60) + "時間" + remaining%60 + "分"
      : Math.floor(remaining/60) + "h " + remaining%60 + "m până la " + (localNow < a ? "răsărit" : "apus"),
    rise: String(rise).slice(11,16), set: String(set).slice(11,16)
  }
}
if (typeof module !== "undefined") Object.assign(module.exports, {displayMeasure, daylightInfo})

// Match exact hours so stale or gapped data cannot masquerade as the current hour.
function rainHours(report, now) {
  var h = report && report.hourly, offset = Number(report && report.utc_offset_seconds || 0)*1000
  var hour = Math.floor((now+offset)/3600000)*3600000
  return [0,1].map(function(step) {
    var stamp = new Date(hour+step*3600000).toISOString().slice(0,16)
    var index = h && h.time ? h.time.indexOf(stamp) : -1
    var value = index < 0 ? null : numberOrNull(h.precipitation_probability && h.precipitation_probability[index])
    return {time:stamp.slice(11), rain:value === null ? null : Math.round(Math.max(0,Math.min(100,value)))}
  })
}
if (typeof module !== "undefined") module.exports.rainHours = rainHours

function headingOut(report, now, stale, lang) {
  var ja = lang === "ja"
  if (stale) return ja ? "予報が古くなっています。出かける前に更新してください。" : "Prognoza este veche — actualizează înainte să pleci."
  var h = report && report.hourly
  if (!h || !h.time) return ja ? "1時間ごとの降水予報を待っています…" : "Se așteaptă prognoza orară de ploaie…"
  var offset = Number(report.utc_offset_seconds || 0)*1000
  var hour = Math.floor((now+offset)/3600000)*3600000
  var rows = []
  for (var i=0; i<6; i++) {
    var stamp = new Date(hour+i*3600000).toISOString().slice(0,16)
    var index = h.time.indexOf(stamp)
    var rain = index < 0 ? null : numberOrNull(h.precipitation_probability && h.precipitation_probability[index])
    if (rain === null || rain < 0 || rain > 100)
      return ja ? "1時間ごとの降水予報が不完全です。出かける前に予報を確認してください。" : "Prognoza orară este incompletă — verifică vremea înainte să pleci."
    rows.push({time:stamp.slice(11), rain:Math.round(rain)})
  }
  var values=rows.map(function(r) { return r.rain }), max=Math.max.apply(null,values), min=Math.min.apply(null,values)
  var summary
  if (rows[0].rain >= 50) summary = ja ? "傘を持って出かけましょう · この1時間の降水確率 " + rows[0].rain + "%。" : "Ia o umbrelă · șanse de ploaie " + rows[0].rain + "% în această oră."
  else {
    var wet = rows.findIndex(function(r) { return r.rain >= 50 })
    if (wet > 0) summary = ja ? rows[wet].time + "に降水確率が" + rows[wet].rain + "%まで上がります。" : "Șansele de ploaie cresc la " + rows[wet].rain + "% la ora " + rows[wet].time + "."
    else if (max <= 20) summary = ja ? "この先6時間の降水確率は" + max + "%以下です。" : "Șansele de ploaie rămân la sau sub " + max + "% în următoarele șase ore."
    else summary = ja ? "この先6時間の降水確率は" + min + "〜" + max + "%です。" : "Șanse de ploaie între " + min + " și " + max + "% în următoarele șase ore."
  }
  // Recommend only complete future two-hour windows with both chances <= 30%.
  var best=-1, score=Infinity
  for (var j=1;j<5;j++) {
    var peak=Math.max(rows[j].rain,rows[j+1].rain), sum=rows[j].rain+rows[j+1].rain
    if (peak <= 30 && sum < score) { best=j; score=sum }
  }
  if (best >= 0 && max > 20) {
    var end = new Date(hour+(best+2)*3600000).toISOString().slice(11,16)
    summary += ja ? " 雨が少なめの時間帯: " + rows[best].time + "〜" + end + "。" : " Interval cu mai puțină ploaie: " + rows[best].time + "–" + end + "."
  }
  return summary
}
if (typeof module !== "undefined") module.exports.headingOut = headingOut

// ---- Japan: JMA nowcast, warnings and language helpers.
function inJapan(lat, lon) {
  var a = numberOrNull(lat), b = numberOrNull(lon)
  return a !== null && b !== null && a >= 20 && a <= 48 && b >= 118 && b <= 150
}
// Nowcast frame times are epoch seconds; the radar is always read in JST.
function jstTime(seconds) {
  return new Date((Number(seconds) + 9*3600)*1000).toISOString().slice(11, 16)
}
var RAIN_BANDS = ["0", "<1", "1–5", "5–10", "10–20", "20–30", "30–50", "50–80", "80+"]
var RAIN_COLORS = ["transparent", "#f2f2ff", "#a0d2ff", "#218cff", "#0041ff", "#faf500", "#ff9900", "#ff2800", "#b40068"]
function rainBand(level, lang) {
  var band = RAIN_BANDS[Math.max(0, Math.min(8, parseInt(level, 10) || 0))]
  return (lang === "ja" ? band.replace("–", "〜") : band) + " mm/h"
}
// Radar-based short-term outlook for the exact location, or "" when unusable.
function nowcastSummary(nowcast, now, lang) {
  var ja = lang === "ja"
  var points = nowcast && nowcast.points
  if (!points || !points.length || points[0].forecast) return ""
  if (now/1000 - Number(points[0].time) > 1800) return ""
  var observed = points[0], ahead = points.slice(1)
  function minutes(p) { return Math.max(0, Math.round((Number(p.time) - now/1000) / 60)) }
  function peak(list) { return list.reduce(function(m, p) { return Math.max(m, Number(p.level) || 0) }, 0) }
  if (observed.level > 0) {
    var dry = ahead.find(function(p) { return !p.level })
    if (dry) return ja ? "☂ レーダー: 現在雨（" + rainBand(observed.level, lang) + "）。" + jstTime(dry.time) + "ごろ（約" + minutes(dry) + "分後）に止む見込み。"
                       : "☂ Radar: plouă acum (" + rainBand(observed.level, lang) + "), se oprește în jur de " + jstTime(dry.time) + " (în ~" + minutes(dry) + " min)."
    return ja ? "☂ レーダー: 雨が続く見込み（最大 " + rainBand(Math.max(observed.level, peak(ahead)), lang) + "）。"
              : "☂ Radar: ploaia continuă următoarea oră (până la " + rainBand(Math.max(observed.level, peak(ahead)), lang) + ")."
  }
  var wet = ahead.find(function(p) { return p.level > 0 })
  if (wet) {
    var strongest = rainBand(peak(ahead), lang)
    return ja ? "☂ レーダー: " + jstTime(wet.time) + "ごろ（約" + minutes(wet) + "分後）に雨が降り出す見込み（最大 " + strongest + "）。"
              : "☂ Radar: ploaie probabilă în jurul orei " + jstTime(wet.time) + " (în ~" + minutes(wet) + " min), până la " + strongest + "."
  }
  return ja ? "レーダー: 1時間以内に雨の予想はありません。" : "Radar: fără ploaie estimată în următoarea oră."
}
function warningColors(severity) {
  if (severity === "emergency") return {fill: "#0c000c", text: "#ffffff", border: "#aa00aa"}
  if (severity === "urgent") return {fill: "#aa00aa", text: "#ffffff", border: "#aa00aa"}
  if (severity === "warning") return {fill: "#ff2800", text: "#ffffff", border: "#ff2800"}
  return {fill: "#f2e700", text: "#1a1a1a", border: "#f2e700"}
}
function warningLabel(item, lang) {
  if (!item) return ""
  var ja = lang === "ja"
  var level = item.leveled ? (ja ? "レベル" : "Level ") + Math.round(Number(item.level) / 10) + " " : ""
  var extra = ja ? item.additionsJa : item.additionsEn
  return level + (ja ? item.ja : item.en) + (extra && extra.length ? (ja ? "（" + extra.join("・") + "）" : " (" + extra.join(", ") + ")") : "")
}
function maxWarningLevel(report) {
  var items = report && report.items
  if (!items || !items.length) return 0
  return items.reduce(function(m, w) { return Math.max(m, Number(w.level) || 0) }, 0)
}
function dayShort(dateString, lang) {
  if (!dateString) return ""
  var d = new Date(dateString + "T12:00:00")
  if (isNaN(d.getTime())) return ""
  return lang === "ja" ? ["日","月","火","水","木","金","土"][d.getDay()] + "曜"
                       : ["DUM","LUN","MAR","MIE","JOI","VIN","SÂM"][d.getDay()]
}
function languageFromLocale(localeName) {
  return /^ja([_-]|$)/.test(String(localeName || "")) ? "ja" : "en"
}
// Saved values only; null means "not saved", so callers keep their defaults.
// FileView can deliver an empty read during startup, which must not reset a
// saved choice back to the locale default.
function parsePreferences(raw) {
  var none = {language: null, animations: null}
  try {
    var data = JSON.parse(String(raw || ""))
    if (!data || typeof data !== "object") return none
    return {language: data.language === "ja" || data.language === "en" ? data.language : null,
            animations: typeof data.animations === "boolean" ? data.animations : null}
  } catch (e) {
    return none
  }
}
if (typeof module !== "undefined") Object.assign(module.exports, {inJapan, jstTime, rainBand, nowcastSummary, warningColors, warningLabel, maxWarningLevel, dayShort, languageFromLocale, parsePreferences})

// ---- Location search. Japanese text goes to the GSI address search, which
//      knows wards and towns; romaji goes to Open-Meteo restricted to Japan.
function isJapaneseText(text) {
  return /[぀-ヿ㐀-鿿]/.test(String(text || ""))
}
var PREFECTURE = /^(東京都|北海道|京都府|大阪府|.{2,3}県)/
function parseGsiResults(raw) {
  try {
    var data = JSON.parse(String(raw || "[]"))
    if (!data || !data.length) return []
    var seen = {}, rows = []
    for (var i = 0; i < data.length; i++) {
      var r = data[i], title = r && r.properties ? String(r.properties.title || "") : ""
      var c = r && r.geometry && r.geometry.coordinates
      if (!title || !c || c.length < 2 || !isFinite(Number(c[0])) || !isFinite(Number(c[1])) || seen[title]) continue
      seen[title] = true
      var prefecture = (title.match(PREFECTURE) || [""])[0]
      var rank = prefecture && /(都|道|府|県|市|区|町|村)$/.test(title) ? 0 : prefecture ? 1 : 2
      rows.push({rank: rank, name: title.slice(prefecture.length) || title, description: prefecture,
                 latitude: Number(c[1]), longitude: Number(c[0])})
    }
    rows.sort(function(a, b) { return a.rank - b.rank || a.name.length - b.name.length })
    return rows.slice(0, 5).map(function(r) { return {name: r.name, description: r.description, latitude: r.latitude, longitude: r.longitude} })
  } catch (e) {
    return []
  }
}
function geocodeUrl(query, lang) {
  var q = encodeURIComponent(String(query || ""))
  return isJapaneseText(query) ? "https://msearch.gsi.go.jp/address-search/AddressSearch?q=" + q
    : "https://geocoding-api.open-meteo.com/v1/search?name=" + q + "&count=5&countryCode=JP&language=" + (lang === "ja" ? "ja" : "en") + "&format=json"
}
if (typeof module !== "undefined") Object.assign(module.exports, {isJapaneseText, parseGsiResults, geocodeUrl})

// ---- Sun events (NOAA solar equations, about a minute of accuracy).
// Returns epoch ms for the sun crossing `altitudes` (degrees) on a local date,
// as [rising, setting] pairs; null where the sun never reaches that altitude.
function solarCrossings(lat, lon, dateString, offsetSeconds, altitudes) {
  var la = numberOrNull(lat), lo = numberOrNull(lon)
  var midnight = Date.parse(String(dateString) + "T00:00:00Z")
  if (la === null || lo === null || isNaN(midnight)) return altitudes.map(function() { return null })
  var rad = Math.PI / 180
  var jd = (midnight + 12 * 3600000 - Number(offsetSeconds || 0) * 1000) / 86400000 + 2440587.5
  var t = (jd - 2451545) / 36525
  var l0 = (280.46646 + t * (36000.76983 + t * 0.0003032)) % 360
  var m = 357.52911 + t * (35999.05029 - 0.0001537 * t)
  var e = 0.016708634 - t * (0.000042037 + 0.0000001267 * t)
  var c = Math.sin(m * rad) * (1.914602 - t * (0.004817 + 0.000014 * t)) + Math.sin(2 * m * rad) * (0.019993 - 0.000101 * t) + Math.sin(3 * m * rad) * 0.000289
  var omega = 125.04 - 1934.136 * t
  var lambda = l0 + c - 0.00569 - 0.00478 * Math.sin(omega * rad)
  var eps = 23 + (26 + (21.448 - t * (46.815 + t * (0.00059 - t * 0.001813))) / 60) / 60 + 0.00256 * Math.cos(omega * rad)
  var decl = Math.asin(Math.sin(eps * rad) * Math.sin(lambda * rad))
  var y = Math.pow(Math.tan(eps * rad / 2), 2)
  var eq = 4 / rad * (y * Math.sin(2 * l0 * rad) - 2 * e * Math.sin(m * rad) + 4 * e * y * Math.sin(m * rad) * Math.cos(2 * l0 * rad)
           - 0.5 * y * y * Math.sin(4 * l0 * rad) - 1.25 * e * e * Math.sin(2 * m * rad))
  // Solar noon in minutes after local midnight.
  var noon = 720 - 4 * lo - eq + Number(offsetSeconds || 0) / 60
  return altitudes.map(function(alt) {
    var cosH = (Math.sin(alt * rad) - Math.sin(la * rad) * Math.sin(decl)) / (Math.cos(la * rad) * Math.cos(decl))
    if (cosH < -1 || cosH > 1) return null
    var h = Math.acos(cosH) / rad * 4
    var base = midnight - Number(offsetSeconds || 0) * 1000
    return [base + (noon - h) * 60000, base + (noon + h) * 60000]
  })
}

function clockAt(ms, offsetSeconds) {
  return ms === null || ms === undefined || !isFinite(ms) ? "—" : new Date(ms + Number(offsetSeconds || 0) * 1000).toISOString().slice(11, 16)
}
function spanLabel(minutes, lang) {
  var n = Math.max(0, Math.round(minutes)), h = Math.floor(n / 60), m = n % 60
  return lang === "ja" ? (h ? h + "時間" : "") + m + "分" : (h ? h + "h " : "") + m + "m"
}

// Everything the sunrise or sunset card shows. Official rise/set times come
// from Open-Meteo; twilight and golden hour are calculated.
function sunCard(report, now, kind, lang, moon) {
  var ja = lang === "ja", offset = Number(report && report.utc_offset_seconds || 0)
  var d = report && report.daily, today = localDate(report, now)
  var index = d && d.time ? d.time.indexOf(today) : -1
  function official(key, i) { var v = d && d[key] && i >= 0 ? d[key][i] : null; return v ? Date.parse(v + "Z") - offset * 1000 : null }
  var rise = official("sunrise", index), set = official("sunset", index)
  var riseNext = official("sunrise", index < 0 ? -1 : index + 1)
  var calc = solarCrossings(report && report.latitude, report && report.longitude, today, offset, [-6, 6])
  var twilight = calc[0], golden = calc[1]
  function tr(en, jp) { return ja ? jp : en }
  var card = {marks: [], sunFrac: -1, nowFrac: -1, metrics: [], subtitle: "—", footer: ""}
  function place(from, to) {
    if (from === null || to === null) return
    var start = from - 25 * 60000, span = to + 25 * 60000 - start
    card.frac = function(ms) { return (ms - start) / span }
    if (now >= start && now <= start + span) card.nowFrac = (now - start) / span
  }
  if (kind === "sunrise") {
    var dawn = twilight ? twilight[0] : null, goldenEnd = golden ? golden[0] : null
    var shift = rise !== null && riseNext !== null ? Math.round((riseNext - 86400000 - rise) / 60000) : null
    card.subtitle = rise !== null && now < rise ? tr("Răsărit în ", "日の出まで") + spanLabel((rise - now) / 60000, lang)
      : riseNext !== null ? tr("Următorul răsărit în ", "次の日の出まで") + spanLabel((riseNext - now) / 60000, lang) : "—"
    card.metrics = [
      {label: tr("ZORI", "夜明け"), value: clockAt(dawn, offset)},
      {label: tr("RĂSĂRIT", "日の出"), value: clockAt(rise, offset)},
      {label: tr("ORĂ DE AUR", "ゴールデンアワー"), value: rise !== null && goldenEnd !== null ? clockAt(rise, offset) + "–" + clockAt(goldenEnd, offset) : "—"},
      {label: tr("MÂINE", "明日の日の出"), value: clockAt(riseNext, offset) + (shift === null ? "" : " (" + (shift > 0 ? "+" : "") + shift + tr("m", "分") + ")")}
    ]
    place(dawn, goldenEnd)
    if (card.frac) {
      card.marks = [{frac: card.frac(dawn), label: tr("ZORI", "夜明け"), time: clockAt(dawn, offset)},
                    {frac: card.frac(rise), label: tr("RĂSĂRIT", "日の出"), time: clockAt(rise, offset)},
                    {frac: card.frac(goldenEnd), label: tr("SFÂRȘIT ORĂ AUR", "黄金の時間 終"), time: clockAt(goldenEnd, offset)}]
      card.sunFrac = card.frac(rise)
    }
    card.footer = tr("Zori: soare la 6° sub orizont · oră de aur: soare sub 6°", "夜明け: 太陽高度 −6° · ゴールデンアワー: 太陽高度 6° 未満")
  } else {
    var goldenStart = golden ? golden[1] : null, dusk = twilight ? twilight[1] : null
    var length = rise !== null && set !== null ? (set - rise) / 1000 : null
    // Day-length change uses calculated times: Open-Meteo rounds to the minute.
    var tomorrow = d && d.time && index >= 0 ? d.time[index + 1] : null
    var dayToday = solarCrossings(report && report.latitude, report && report.longitude, today, offset, [-0.833])[0]
    var dayNext = tomorrow ? solarCrossings(report.latitude, report.longitude, tomorrow, offset, [-0.833])[0] : null
    var change = dayToday && dayNext ? Math.round(((dayNext[1] - dayNext[0]) - (dayToday[1] - dayToday[0])) / 1000) : null
    var changeText = change === null ? "" : Math.abs(change) < 5 ? tr(" · aproximativ la fel mâine", " · 明日もほぼ同じ")
      : tr(" · mâine cu " + Math.floor(Math.abs(change) / 60) + "m " + Math.abs(change) % 60 + "s mai " + (change < 0 ? "scurtă" : "lungă"),
           " · 明日は" + Math.floor(Math.abs(change) / 60) + "分" + Math.abs(change) % 60 + "秒" + (change < 0 ? "短く" : "長く"))
    card.subtitle = length === null ? "—" : tr("Durată zi ", "日照時間 ") + spanLabel(length / 60, lang) + changeText
    card.metrics = [
      {label: tr("ORĂ DE AUR", "ゴールデンアワー"), value: goldenStart !== null && set !== null ? clockAt(goldenStart, offset) + "–" + clockAt(set, offset) : "—"},
      {label: tr("APUS", "日の入り"), value: clockAt(set, offset)},
      {label: tr("AMURG", "夕暮れ"), value: clockAt(dusk, offset)},
      {label: tr("LUNĂ", "月"), value: moon ? (ja ? moon.ja : moon.en.split(" · ")[0]) : "—"}
    ]
    place(goldenStart, dusk)
    if (card.frac) {
      card.marks = [{frac: card.frac(goldenStart), label: tr("ORĂ DE AUR", "黄金の時間"), time: clockAt(goldenStart, offset)},
                    {frac: card.frac(set), label: tr("APUS", "日の入り"), time: clockAt(set, offset)},
                    {frac: card.frac(dusk), label: tr("AMURG", "夕暮れ"), time: clockAt(dusk, offset)}]
      card.sunFrac = card.frac(set)
    }
    card.footer = moon ? tr("Vârsta lunii " + moon.age.toFixed(1) + " zile · " + Math.round(moon.fraction * 100) + "% iluminată · " + moon.en,
                            "月齢 " + moon.age.toFixed(1) + " · 輝面比 " + Math.round(moon.fraction * 100) + "% · " + moon.ja) : ""
  }
  delete card.frac
  return card
}
if (typeof module !== "undefined") Object.assign(module.exports, {solarCrossings, clockAt, spanLabel, sunCard})

// ---- Wind. Open-Meteo reports km/h; JMA and Japanese forecasts use m/s.
// Beaufort names follow the JMA 風力階級.
var BEAUFORT = [
  [0.3, "静穏", "Calm", "煙がまっすぐ昇る", "Fumul se ridică drept"],
  [1.6, "至軽風", "Adiere ușoară", "煙がなびく", "Fumul se înclină ușor"],
  [3.4, "軽風", "Briză slabă", "顔に風を感じ、木の葉が動く", "Vântul se simte pe față, frunzele foșnesc"],
  [5.5, "軟風", "Briză ușoară", "木の葉や小枝がたえず動く", "Frunzele și crenguțele se mișcă continuu"],
  [8.0, "和風", "Briză moderată", "砂ぼこりが立ち、紙片が舞う", "Ridică praful și hârtiile ușoare"],
  [10.8, "疾風", "Briză proaspătă", "葉のある低木が揺れ始める", "Copacii mici se clatină"],
  [13.9, "雄風", "Vânt potrivit", "大枝が動き、傘がさしにくい", "Crengile mari se mișcă, umbrela se ține greu"],
  [17.2, "強風", "Vânt tare", "樹木全体が揺れ、風に向かって歩きにくい", "Copacii se leagănă, mersul contra vântului e greu"],
  [20.8, "疾強風", "Vânt puternic", "小枝が折れ、風に向かって歩けない", "Rupe crengi, mersul contra vântului e imposibil"],
  [24.5, "大強風", "Vânt foarte tare", "屋根瓦が飛ぶなどの被害が出る", "Vânt violent"],
  [28.5, "全強風", "Furtună", "樹木が根こそぎになる", "Furtună puternică"],
  [32.7, "暴風", "Furtună violentă", "広い範囲で被害が出る", "Uragan"],
  [Infinity, "颶風", "Forță de uragan", "甚大な被害が出る", "Devastation"]
]
function metresPerSecond(kmh) {
  var n = numberOrNull(kmh)
  return n === null ? null : n / 3.6
}
function beaufort(kmh) {
  var ms = metresPerSecond(kmh)
  if (ms === null) return null
  for (var i = 0; i < BEAUFORT.length; i++) if (ms < BEAUFORT[i][0]) return {force: i, ja: BEAUFORT[i][1], en: BEAUFORT[i][2], effectJa: BEAUFORT[i][3], effectEn: BEAUFORT[i][4]}
  return null
}
// Main and secondary units: m/s first in Japanese, km/h (or mph) first in English.
function windUnits(kmh, lang, imperial) {
  var n = numberOrNull(kmh)
  if (n === null) return {main: "—", alt: ""}
  var ms = (n / 3.6).toFixed(1) + " m/s"
  var local = imperial ? Math.round(n * 0.621371) + " mph" : Math.round(n) + " km/h"
  return lang === "ja" ? {main: ms, alt: local} : {main: local, alt: ms}
}
// Exact hourly rows from now, as with the temperature strip.
function windHours(report, now, count) {
  var h = report && report.hourly
  if (!h || !h.time || !h.wind_speed_10m) return []
  var offset = Number(report.utc_offset_seconds || 0) * 1000
  var hour = Math.floor((now + offset) / 3600000) * 3600000
  var out = []
  for (var i = 0; i < (count || 24); i++) {
    var stamp = new Date(hour + i * 3600000).toISOString().slice(0, 16)
    var index = h.time.indexOf(stamp)
    if (index < 0) break
    out.push({time: stamp.slice(11), speed: numberOrNull(h.wind_speed_10m[index]),
              gust: numberOrNull(h.wind_gusts_10m && h.wind_gusts_10m[index]),
              direction: numberOrNull(h.wind_direction_10m && h.wind_direction_10m[index])})
  }
  return out
}
// JMA 「風の強さと吹き方」 bands (mean wind), else a gust note, else the Beaufort effect.
function windImpact(meanKmh, gustKmh, lang) {
  var ja = lang === "ja", mean = metresPerSecond(meanKmh), gust = metresPerSecond(gustKmh)
  if (mean === null) return ""
  var bands = [
    [30, "猛烈な風", "Vânt violent", "屋外での行動は極めて危険", "statul afară este extrem de periculos"],
    [20, "非常に強い風", "Vânt foarte puternic", "何かにつかまっていないと立っていられない", "este greu să stai în picioare"],
    [15, "強い風", "Vânt puternic", "風に向かって歩けず、転倒する人も出る", "imposibil de mers contra vântului"],
    [10, "やや強い風", "Vânt destul de tare", "風に向かって歩きにくく、傘がさせない", "greu de mers contra vântului; umbrelele nu rezistă"]
  ]
  for (var i = 0; i < bands.length; i++) if (mean >= bands[i][0])
    return ja ? "気象庁の目安: " + bands[i][1] + " — " + bands[i][3] : "Repere JMA: " + bands[i][2] + " — " + bands[i][4]
  if (gust !== null && gust >= 10)
    return ja ? "突風 " + gust.toFixed(0) + " m/s — 傘があおられることがあります" : "Rafale până la " + gust.toFixed(0) + " m/s — umbrelele se pot întoarce"
  var b = beaufort(meanKmh)
  return ja ? "風力" + b.force + "（" + b.ja + "）: " + b.effectJa : "Forța " + b.force + " (" + b.en + "): " + b.effectEn.toLowerCase()
}
if (typeof module !== "undefined") Object.assign(module.exports, {metresPerSecond, beaufort, windUnits, windHours, windImpact})

// Today plus the next five days for the outlook row. Open-Meteo first; wttr.in
// (three days, today included) as the fallback.
function outlookDays(report, dailyForecastReport, todayString) {
  var today = String(todayString || "")
  var daily = dailyForecastReport && dailyForecastReport.daily
  var out = []
  if (daily && daily.time) {
    for (var i = 0; i < daily.time.length && out.length < 6; i++) {
      var date = String(daily.time[i]).slice(0, 10)
      if (date < today) continue
      var maxC = daily.temperature_2m_max ? daily.temperature_2m_max[i] : "", minC = daily.temperature_2m_min ? daily.temperature_2m_min[i] : ""
      out.push({date: date, isToday: date === today,
                maxtempC: roundedTemp(maxC), mintempC: roundedTemp(minC),
                maxtempF: roundedTemp(celsiusToFahrenheit(maxC)), mintempF: roundedTemp(celsiusToFahrenheit(minC)),
                openMeteoWeatherCode: daily.weather_code ? daily.weather_code[i] : null,
                rain: numberOrNull(daily.precipitation_probability_max && daily.precipitation_probability_max[i])})
    }
    if (out.length) return out
  }
  var days = report && report.weather ? report.weather : []
  for (var j = 0; j < days.length && out.length < 6; j++) {
    var d = String(days[j].date || "").slice(0, 10)
    if (d < today) continue
    var copy = Object.assign({}, days[j])
    copy.isToday = d === today
    copy.rain = null
    out.push(copy)
  }
  return out
}
if (typeof module !== "undefined") module.exports.outlookDays = outlookDays

// ---- Bounded downloads. Quickshell's StdioCollector keeps the whole response
// in shell memory, so every curl is capped well above real payloads (wttr j1
// is ~40 KB, Open-Meteo ~10 KB). curl aborts at the cap even without a
// Content-Length; the truncated JSON then fails to parse and is retried.
var MAX_RESPONSE_BYTES = 1048576
function curlCommand(seconds, url) {
  return ["curl", "-fsS", "--max-time", String(seconds), "--max-filesize", String(MAX_RESPONSE_BYTES), "--", String(url)]
}
if (typeof module !== "undefined") Object.assign(module.exports, {MAX_RESPONSE_BYTES, curlCommand})
