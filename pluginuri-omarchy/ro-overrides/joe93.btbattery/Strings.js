// UI strings for joe93.btbattery, keyed by a stable id with (es, en) values.
// Picked from the `language` setting: "auto" follows the system locale, while
// "es"/"en" force either. Stored option VALUES ("All devices", "Game
// controllers", ...) are deliberately NOT translated — they are keys the
// backend matches against; only their displayed labels change.
.pragma library

var ES = {
  title: "Baterie Bluetooth",

  summaryLoading: "Batería Bluetooth",
  summaryEmpty: "Batería Bluetooth\nNo hay dispositivos",
  deviceCount: "{n} dispositivo",
  deviceCountPlural: "{n} dispositivos",
  lowest: " · mínimo {p}%",
  noBatteryAvail: " · sin batería",
  clickOpen: "Clic para abrir el panel de batería",

  deviceFallback: "Dispositivo Bluetooth",
  usbPowered: "USB",
  battUnavailable: "Batería no disponible",
  charging: "Cargando",
  connected: "Conectado",
  paired: "Vinculado",

  settings: "Configuración",
  diagnostics: "Diagnóstico",
  refreshing: "Refrescando…",
  updated: "Actualizado",
  refresh: "Refrescar",
  back: "Volver",

  showTypes: "Mostrar tipos de dispositivos",
  typeAll: "Todos",
  typeGames: "Juegos",
  typeGamesAudio: "Juegos y audio",
  refreshInterval: "Intervalo de refresco",
  lowBatteryAt: "Batería baja al",
  hideNoDevices: "Ocultar si no hay dispositivos",
  notifyLow: "Notificar batería baja",

  readState: "leyendo…",
  errState: "error: {e}",
  noDevicesState: "sin dispositivos",
  deviceHeader: "{n} dispositivo",
  deviceHeaderPlural: "{n} dispositivos",
  withBattery: " · {n} con batería",

  diagBlurb: "Telemetría cruda para depurar: cómo se obtuvo cada valor de batería.",
  connConnected: "conectado",
  connPaired: "vinculado",
  addrLabel: "Dirección  ",
  battFromLabel: "Batería desde  ",
  bluezPresent: " · BlueZ Battery1 presente",

  notifLowTitle: "Batería baja: {name}",
  notifLowBody: "Solo queda {p}%"
}

var EN = {
  title: "Baterie Bluetooth",

  summaryLoading: "Baterie Bluetooth",
  summaryEmpty: "Baterie Bluetooth\nNiciun dispozitiv găsit",
  deviceCount: "{n} dispozitiv",
  deviceCountPlural: "{n} dispozitive",
  lowest: " · minim {p}%",
  noBatteryAvail: " · fără baterie",
  clickOpen: "Clic pentru a deschide panoul de baterie",

  deviceFallback: "Dispozitiv Bluetooth",
  usbPowered: "Alimentat USB",
  battUnavailable: "Baterie indisponibilă",
  charging: "Se încarcă",
  connected: "Conectat",
  paired: "Asociat",

  settings: "Setări",
  diagnostics: "Diagnostic",
  refreshing: "Se reîmprospătează…",
  updated: "Actualizat",
  refresh: "Reîmprospătează",
  back: "Înapoi",

  showTypes: "Afișează tipuri de dispozitive",
  typeAll: "Toate",
  typeGames: "Jocuri",
  typeGamesAudio: "Jocuri și audio",
  refreshInterval: "Interval de actualizare",
  lowBatteryAt: "Baterie scăzută la",
  hideNoDevices: "Ascunde când nu sunt dispozitive",
  notifyLow: "Notifică la baterie scăzută",

  readState: "se citește…",
  errState: "eroare: {e}",
  noDevicesState: "fără dispozitive",
  deviceHeader: "{n} dispozitiv",
  deviceHeaderPlural: "{n} dispozitive",
  withBattery: " · {n} cu baterie",

  diagBlurb: "Telemetrie brută pentru depanare: cum a fost obținută fiecare valoare a bateriei.",
  connConnected: "conectat",
  connPaired: "asociat",
  addrLabel: "Adresă  ",
  battFromLabel: "Baterie de la  ",
  bluezPresent: " · BlueZ Battery1 prezent",

  notifLowTitle: "Baterie scăzută: {name}",
  notifLowBody: "Doar {p}% rămas"
}