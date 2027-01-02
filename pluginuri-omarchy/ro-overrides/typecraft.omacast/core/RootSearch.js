
var SUGGESTIONS_LIMIT = 6

var FALLBACKS = []

// Web searches as root commands with an inline argument pill (ref 04 §2.2
// "inline argument inputs"; Raycast ships these as quicklinks) [D].
function webSearch(fallback, keywords) {
  return {
    id: "builtin:" + fallback.id.slice("fallback:".length) + "-search",
    title: fallback.title,
    subtitle: "Link rapid",
    glyph: fallback.icon,
    keywords: keywords,
    arguments: [{ name: "query", placeholder: "Găsire", required: true }],
    run: { url: fallback.url }
  }
}

var BUILTINS = [
  {
    id: "builtin:omarchy-menu",
    title: "Meniul Omarchy",
    subtitle: "Deschide meniul original Omarchy",
    keywords: ["menu", "meniu", "omarchy"],
    run: { summon: "omarchy.menu", payload: "{\"menu\":\"root\"}" },
    rootSearch: { when: "always" }
  },
  {
    id: "builtin:plugins-toggle",
    title: "Activează / Dezactivează Plugin",
    subtitle: "Pluginuri Omarchy",
    glyph: "\uf1e6",
    keywords: ["plugin", "plugins", "pluginuri", "activeaza", "dezactiveaza", "enable", "disable", "omarchy"],
    run: { summon: "omarchy.menu", payload: "{\"menu\":\"setup.plugin.toggle\"}" },
    rootSearch: { when: "always" }
  },
  {
    id: "builtin:plugins-enable",
    title: "Activează Plugin Omarchy",
    subtitle: "Pluginuri Omarchy",
    glyph: "\uf058",
    keywords: ["plugin", "plugins", "pluginuri", "activeaza", "enable", "porneste", "omarchy"],
    run: { summon: "omarchy.menu", payload: "{\"menu\":\"setup.plugin.enable\"}" },
    rootSearch: { when: "always" }
  },
  {
    id: "builtin:plugins-disable",
    title: "Dezactivează Plugin Omarchy",
    subtitle: "Pluginuri Omarchy",
    glyph: "\uf05c",
    keywords: ["plugin", "plugins", "pluginuri", "dezactiveaza", "disable", "opreste", "omarchy"],
    run: { summon: "omarchy.menu", payload: "{\"menu\":\"setup.plugin.disable\"}" },
    rootSearch: { when: "always" }
  },
  {
    id: "builtin:clipboard-history",
    title: "Istoric Clipboard",
    subtitle: "Istoric Clipboard",
    glyph: "\uf0ea",                     // nf-fa-clipboard
    keywords: ["clipboard", "istoric", "history", "paste", "copy", "lipire", "copiere"],
    run: { push: { kind: "clipboard", title: "Istoric Clipboard" } },
    rootSearch: { when: "always" }
  },
  {
    id: "builtin:switch-theme",
    title: "Schimbă Tema",
    subtitle: "Omarchy",
    glyph: "\uf1fc",                     // nf-fa-paint_brush
    keywords: ["theme", "tema", "teme", "aspect", "culori", "omarchy"],
    run: { push: { kind: "theme", title: "Schimbă Tema" } },
    // Replaces Omarchy's theme picker in omacast's results. [D]
    supersedes: ["omarchy:appearance.theme"],
    rootSearch: { when: "always" }
  },
  {
    id: "builtin:emoji-picker",
    title: "Emoji și Simboluri",
    subtitle: "Emoji și Simboluri",
    glyph: "\uf118",                     // nf-fa-smile_o
    keywords: ["emoji", "emoticon", "simboluri", "symbols", "picker"],
    run: { push: { kind: "emoji", title: "Emoji și Simboluri" } },
    rootSearch: { when: "always" }
  },
  {
    id: "builtin:calculator-history",
    title: "Istoric Calculator",
    subtitle: "Calculator",
    glyph: "\uf1da",                     // nf-fa-history
    keywords: ["calculator", "calc", "istoric", "calcule", "conversii"],
    run: { push: { kind: "calculator-history", title: "Istoric Calculator" } },
    rootSearch: { when: "always" }
  }
]

function words(value) {
  return String(value || "").replace(/([a-z0-9])([A-Z])/g, "$1 $2").replace(/[._:/\\-]+/g, " ").trim()
}

function appCandidate(entry) {
  var desktopId = String(entry.id || "")
  var keywords = []
  if (entry.genericName) keywords.push(String(entry.genericName))
  try {
    if (entry.keywords && entry.keywords.length) for (var i = 0; i < entry.keywords.length; i++) if (entry.keywords[i]) keywords.push(String(entry.keywords[i]))
  } catch (e) {}
  return {
    id: "app:" + desktopId,
    type: "application",
    kind: "app",
    title: String(entry.name || desktopId),
    subtitle: "",
    keywords: keywords,
    bundleId: desktopId,
    typeLabel: "Program",
    appId: desktopId,
    windowKeys: appWindowKeys(entry),
    iconName: String(entry.icon || ""),
    rootSearch: { when: "always" }
  }
}

// host+path of a web app URL, the shape both sides of the match reduce to.
// The trailing slash is dropped rather than forced: web apps disagree on it.
function webappKey(url) {
  return "webapp:" + String(url).replace(/^[a-z]+:\/\//i, "").replace(/\/+$/, "").toLowerCase()
}

// Keys a Hyprland window class can match for one desktop entry. No single
// one covers everything: StartupWMClass is the declared answer but often
// wrong or absent, the desktop id covers files named after their class, and
// web apps declare no class at all, so their URL is rebuilt from Exec.
function appWindowKeys(entry) {
  var keys = []
  function add(key) { if (key && keys.indexOf(key) < 0) keys.push(key) }
  add(String(entry.id || "").toLowerCase())
  add(String(entry.startupClass || "").toLowerCase())
  var exec = String(entry.execString || "")
  if (!exec && entry.command && entry.command.length) exec = Array.prototype.join.call(entry.command, " ")
  if (/--app=|webapp/.test(exec)) {
    var url = exec.match(/https?:\/\/[^\s"']+/)
    if (url) add(webappKey(url[0]))
  }
  return keys
}

// Keys for one window class. Chromium-based browsers build a web app's class
// off its URL and the profile directory: chrome-web.whatsapp.com__-Default ->
// web.whatsapp.com. The profile is whatever the user launched with ("Default",
// "Profile 1" -> Profile_1), so the last dash segment is dropped, not matched.
function windowClassKeys(windowClass) {
  var cls = String(windowClass || "").toLowerCase()
  var keys = [cls]
  var url = cls.replace(/^(brave|chrome|chromium)-/, "")
  if (url !== cls) keys.push(webappKey(url.replace(/-[^-]*$/, "").replace(/__/g, "/").replace(/_/g, "/")))
  return keys
}

// Address of the most recently focused window of an app, or "" when none is
// open. focusHistoryID 0 is the focused window, higher is older.
function findAppWindow(clients, keys) {
  if (!keys || !keys.length) return ""
  var best = null
  for (var i = 0; i < (clients || []).length; i++) {
    var c = clients[i]
    if (!c || !c.class || c.mapped === false) continue
    var matches = windowClassKeys(c.class).some(function(k) { return keys.indexOf(k) >= 0 })
    if (matches && (!best || c.focusHistoryID < best.focusHistoryID)) best = c
  }
  return best ? String(best.address) : ""
}

function menuCandidate(tree, item, guards, deps) {
  var crumbs = deps.OmarchyMenu.breadcrumb(tree, item.id)
  var keywords = item.aliases.map(words).filter(function(k) { return k })
  if (item.title && item.title !== item.label) keywords.push(item.title)
  if (item.description) keywords.push(item.description)
  return {
    id: "omarchy:" + item.id,
    type: "command",
    kind: item.kind === "action" ? "omarchy-action" : (item.kind === "link" ? "omarchy-link" : "omarchy-menu"),
    title: item.label,
    subtitle: crumbs.length > 0 ? crumbs.join(" › ") : "Omarchy",
    keywords: keywords,
    typeLabel: item.kind === "action" ? "Comandă" : "Meniu",
    menuId: item.id,
    action: item.action,
    target: item.target,
    provider: item.provider,
    glyph: item.icon,
    glyphFont: item.iconFont,
    checked: !!(item.isCurrent || (guards && guards.checked && guards.checked[item.id])),
    disabled: !!(guards && guards.disabled && guards.disabled[item.id]),
    rootSearch: { when: crumbs.length === 0 ? "always" : "searching" }
  }
}

function builtinCandidate(def) {
  return {
    id: def.id,
    type: "command",
    kind: "builtin",
    title: def.title,
    subtitle: def.subtitle || "",
    keywords: def.keywords || [],
    typeLabel: "Comandă",
    glyph: def.glyph || "",
    glyphFont: def.glyph ? "" : "omarchy",
    run: def.run,
    arguments: def.arguments || [],
    rootSearch: def.rootSearch || { when: "always" }
  }
}

function menuCandidates(tree, guards, providerItems, deps) {
  var out = []
  for (var i = 0; i < tree.order.length; i++) {
    var item = tree.items[tree.order[i]]
    if (!deps.OmarchyMenu.isVisible(tree, guards, item.id)) continue
    out.push(menuCandidate(tree, item, guards, deps))
  }
  var extra = providerItems || {}
  for (var menuId in extra) {
    if (!tree.items[menuId] || !deps.OmarchyMenu.isVisible(tree, guards, menuId)) continue
    for (var j = 0; j < extra[menuId].length; j++) {
      var row = extra[menuId][j]
      var withTree = { items: tree.items, order: tree.order, children: tree.children }
      withTree.items = Object.create(tree.items)
      withTree.items[row.id] = row
      out.push(menuCandidate(withTree, row, guards, deps))
    }
  }
  return out
}

function decorate(candidate, ctx, deps) {
  var out = {}
  for (var k in candidate) out[k] = candidate[k]
  var settings = (ctx.commands && ctx.commands[candidate.id]) || {}
  var visits = (ctx.frecency && ctx.frecency[candidate.id]) || null
  out.alias = settings.alias ? String(settings.alias).toLowerCase() : ""
  out.favoriteOrder = typeof settings.favoriteOrder === "number" ? settings.favoriteOrder : null
  out.frecency = visits ? deps.Frecency.score(visits.anchor, ctx.nowMs / 1000) : 1
  out.openedAt = visits ? visits.openedAt : null
  out.searchTerms = visits && visits.searchTerms ? visits.searchTerms : []
  return out
}

function isEnabled(candidate, ctx) {
  var settings = ctx.commands && ctx.commands[candidate.id]
  return !(settings && settings.enabled === false)
}

function rankOptions(ctx) {
  return { sensitivity: ctx.sensitivity || "medium", nowMs: ctx.nowMs, fleaHits: ctx.fleaHits || null }
}

function fallbackRows(query) {
  return FALLBACKS.map(function(f) {
    return {
      candidate: {
        id: f.id, type: "command", kind: "fallback", title: f.title, subtitle: f.subtitle || query,
        typeLabel: "Găsire web", glyph: f.icon, url: f.url, rootSearch: { when: "searching" }
      },
      record: null
    }
  })
}

// The inline Calculator row (SPEC §7.2 "Calculator" section) for a
// Calculator.evaluate() result. Not a stored candidate: its actions re-run
// the query.
var CALCULATOR_ID = "calculator:result"

function calculatorCandidate(calc) {
  return {
    id: CALCULATOR_ID, type: "command", kind: "calculator",
    title: calc.result, subtitle: calc.input, typeLabel: "Calculator",
    calcKind: calc.kind, calcInput: calc.input, calcResult: calc.result,
    calcInputCaption: calc.inputCaption || "", calcResultCaption: calc.resultCaption || "",
    rootSearch: { when: "searching" }
  }
}

// One saved calculation in Calculator History.
function historyCandidate(entry, nowMs) {
  return {
    id: "calculator-history:" + entry.id, type: "command", kind: "calculator-history",
    title: entry.result, subtitle: entry.query, typeLabel: relativeTime(entry.createdAt, nowMs),
    glyph: "\uf1ec", historyId: entry.id, rootSearch: { when: "always" }   // nf-fa-calculator
  }
}

function relativeTime(ms, nowMs) {
  var s = Math.max(0, Math.round((nowMs - ms) / 1000))
  if (s < 60) return "Chiar acum"
  if (s < 3600) return "Acum " + Math.floor(s / 60) + " min"
  if (s < 86400) return "Acum " + Math.floor(s / 3600) + " h"
  var d = Math.floor(s / 86400)
  return d === 1 ? "Ieri" : "Acum " + d + " zile"
}

// Calculator History (ref 04 App. A calculator.history): newest first,
// filtered by the query, split into Today and Earlier. [I]
function historySections(history, query, nowMs, filter) {
  var list = filter(history, query)
  if (list.length === 0) return []
  var midnight = new Date(nowMs); midnight.setHours(0, 0, 0, 0)
  var todays = [], older = []
  for (var i = 0; i < list.length; i++) (list[i].createdAt >= midnight.getTime() ? todays : older).push({ candidate: historyCandidate(list[i], nowMs), record: null })
  var out = []
  if (todays.length) out.push({ id: "history-today", title: "Astăzi", rows: todays })
  if (older.length) out.push({ id: "history-older", title: "Mai devreme", rows: older })
  return out
}

// The root dropdown (Ctrl+P, ref 04 §2.2 toggleFilter). Raycast's root has
// no dropdown; this one narrows root search by type. [D]
var FILTERS = [
  { id: "all", title: "Toate" },
  { id: "applications", title: "Programe" },
  { id: "commands", title: "Comenzi" }
]

function passesFilter(candidate, filter) {
  if (!filter || filter === "all") return true
  return (candidate.type === "application") === (filter === "applications")
}

function rootSections(candidates, query, ctx, deps) {
  var q = String(query || "").trim()
  var filtered = ctx.filter && ctx.filter !== "all"
  var decorated = []
  for (var i = 0; i < candidates.length; i++) {
    if (!isEnabled(candidates[i], ctx) || !passesFilter(candidates[i], ctx.filter)) continue
    decorated.push(decorate(candidates[i], ctx, deps))
  }
  var opts = rankOptions(ctx)

  if (q) {
    var searchable = decorated.filter(function(c) { return c.rootSearch.when !== "empty" })
    var results = deps.Ranker.rank(searchable, q, opts)
    var sections = []
    if (ctx.calculation && !filtered) sections.push({ id: "calculator", title: "Calculator", rows: [{ candidate: calculatorCandidate(ctx.calculation), record: null }] })
    if (results.length > 0) sections.push({ id: "results", title: "Rezultate", rows: results })
    if (!filtered && FALLBACKS.length) sections.push({ id: "fallback-commands", title: "Folosește „" + q + "” cu…", rows: fallbackRows(q) })
    return sections
  }

  var shown = decorated.filter(function(c) { return c.rootSearch.when !== "searching" || c.favoriteOrder !== null })
  var taken = {}
  var favorites = shown.filter(function(c) { return c.favoriteOrder !== null })
    .sort(function(a, b) { return a.favoriteOrder - b.favoriteOrder })
  favorites.forEach(function(c) { taken[c.id] = true })

  var suggestions = deps.Ranker.rank(decorated.filter(function(c) { return !taken[c.id] && c.frecency > 1 }), "", opts)
    .slice(0, SUGGESTIONS_LIMIT)
  suggestions.forEach(function(r) { taken[r.candidate.id] = true })

  var rest = shown.filter(function(c) { return !taken[c.id] })
  var commands = deps.Ranker.rank(rest.filter(function(c) { return c.type !== "application" }), "", opts)
  var apps = deps.Ranker.rank(rest.filter(function(c) { return c.type === "application" }), "", opts)

  var out = []
  if (favorites.length) out.push({ id: "favorites", title: "Favorite", rows: favorites.map(function(c) { return { candidate: c, record: null } }) })
  if (suggestions.length) out.push({ id: "suggestions", title: "Sugestii", rows: suggestions })
  if (commands.length) out.push({ id: "commands", title: "Comenzi", rows: commands })
  if (apps.length) out.push({ id: "apps", title: "Programe", rows: apps })
  return out
}

function submenuSections(candidates, menuId, query, ctx, deps) {
  var prefix = "omarchy:" + menuId + "."
  var q = String(query || "").trim()
  var inside = []
  for (var i = 0; i < candidates.length; i++) {
    var c = candidates[i]
    if (c.id.indexOf(prefix) !== 0 || !isEnabled(c, ctx)) continue
    var rest = c.id.slice(prefix.length)
    if (!q && rest.indexOf(".") >= 0) continue
    inside.push(decorate(c, ctx, deps))
  }
  if (!q) return inside.length ? [{ id: "menu", title: "", rows: inside.map(function(c) { c.subtitle = ""; return { candidate: c, record: null } }) }] : []
  var ranked = deps.Ranker.rank(inside, q, rankOptions(ctx))
  return ranked.length ? [{ id: "results", title: "Rezultate", rows: ranked }] : []
}

function actionsFor(candidate) {
  if (candidate.kind === "calculator" || candidate.kind === "calculator-history") {
    // ↵ copies, Ctrl ↵ pastes (SPEC §8 Calculator) [O]; delete keys are
    // the Windows `clear` shortcuts (ref 04 §2.8).
    var calc = [
      { id: "copy-answer", title: "Copiază răspunsul", shortcut: "↵", section: "primary", icon: "" },
      { id: "paste-answer", title: "Lipește răspunsul", shortcut: "Ctrl ↵", section: "primary", icon: "" },
      { id: "copy-question-answer", title: "Copiază întrebarea și răspunsul", shortcut: "Ctrl Shift C", section: "copy", icon: "" }
    ]
    if (candidate.kind === "calculator") {
      calc.push({ id: "open-history", title: "Deschide Istoric Calculator", shortcut: "", section: "configure", icon: "" })
    } else {
      calc.push({ id: "delete-entry", title: "Șterge intrarea", shortcut: "Ctrl D", section: "delete", icon: "" })
      calc.push({ id: "delete-all-entries", title: "Șterge tot istoricul", shortcut: "Ctrl Shift D", section: "delete", icon: "" })
    }
    return calc
  }
  var primary
  var list = []
  switch (candidate.kind) {
    case "app": primary = { id: "open", title: "Deschide aplicația", icon: "" }; break
    case "omarchy-action": primary = { id: "open", title: "Rulează", icon: "" }; break
    case "omarchy-menu":
    case "omarchy-link": primary = { id: "open", title: "Deschide meniul", icon: "" }; break
    case "fallback": primary = { id: "open", title: candidate.title, icon: "" }; break
    case "script": primary = { id: "open", title: "Rulează scriptul", icon: "\uf120" }; break
    default: primary = { id: "open", title: "Deschide comanda", icon: "" }
  }
  primary.shortcut = "↵"
  primary.section = "primary"
  list.push(primary)

  if (candidate.kind && candidate.kind.indexOf("omarchy-") === 0)
    list.push({ id: "open-in-omarchy-menu", title: "Deschide în Meniul Omarchy", shortcut: "Ctrl ↵", section: "primary", icon: "" })
  if (candidate.kind === "fallback") return list

  if (candidate.kind === "app") list.push({ id: "open-new", title: "Deschide fereastră nouă", shortcut: "Shift ↵", section: "primary", icon: "" })
  if (candidate.kind === "app") list.push({ id: "copy-id", title: "Copiază ID Desktop", shortcut: "Ctrl Shift C", section: "copy", icon: "" })
  if (candidate.kind === "omarchy-action") list.push({ id: "copy-command", title: "Copiază comanda", shortcut: "Ctrl Shift C", section: "copy", icon: "" })

  if (candidate.favoriteOrder === null || candidate.favoriteOrder === undefined) {
    list.push({ id: "favorite-add", title: "Adaugă la Favorite", shortcut: "Ctrl Shift F", section: "favorites", icon: "" })
  } else {
    list.push({ id: "favorite-remove", title: "Elimină de la Favorite", shortcut: "Ctrl Shift F", section: "favorites", icon: "" })
    list.push({ id: "favorite-up", title: "Mută mai sus la Favorite", shortcut: "Ctrl Alt ↑", section: "favorites", icon: "" })
    list.push({ id: "favorite-down", title: "Mută mai jos la Favorite", shortcut: "Ctrl Alt ↓", section: "favorites", icon: "" })
  }
  list.push({ id: "set-alias", title: candidate.alias ? "Schimbă Alias" : "Setează Alias", shortcut: "", section: "configure", icon: "" })
  if (candidate.alias) list.push({ id: "remove-alias", title: "Elimină Alias", shortcut: "", section: "configure", icon: "" })
  if (candidate.frecency > 1) list.push({ id: "reset-ranking", title: "Resetează poziționarea", shortcut: "", section: "configure", icon: "" })
  list.push({ id: "disable", title: "Dezactivează comanda", shortcut: "Alt Shift D", section: "delete", icon: "" })
  return list
}

function reorderFavorites(commands, id, action) {
  var favs = []
  for (var key in commands) if (typeof commands[key].favoriteOrder === "number") favs.push({ id: key, order: commands[key].favoriteOrder })
  favs.sort(function(a, b) { return a.order - b.order })
  var ids = favs.map(function(f) { return f.id })
  var at = ids.indexOf(id)
  if (action === "favorite-add" && at < 0) ids.push(id)
  else if (action === "favorite-remove" && at >= 0) ids.splice(at, 1)
  else if (action === "favorite-up" && at > 0) { ids.splice(at, 1); ids.splice(at - 1, 0, id) }
  else if (action === "favorite-down" && at >= 0 && at < ids.length - 1) { ids.splice(at, 1); ids.splice(at + 1, 0, id) }
  var out = {}
  for (var i = 0; i < favs.length; i++) out[favs[i].id] = null
  for (var j = 0; j < ids.length; j++) out[ids[j]] = j
  return out
}

function fallbackUrl(candidate, query) {
  return String(candidate.url || "").replace("{query}", encodeURIComponent(String(query || "").trim()))
}

// {name} placeholders filled from argument values, URL-encoded.
function fillArguments(template, values) {
  return String(template || "").replace(/\{(\w+)\}/g, function(_, name) {
    return encodeURIComponent(String((values && values[name]) || "").trim())
  })
}

// Index of the first required argument left empty, or -1.
function missingArgument(defs, values) {
  for (var i = 0; i < (defs || []).length; i++) {
    if (defs[i].required && !String((values && values[defs[i].name]) || "").trim()) return i
  }
  return -1
}

// Destructive commands ask first, as Raycast's System commands do ("Are
// you sure you want to shut down?", ref 04 §1) [O]. Omarchy's own scripts
// don't confirm.
var CONFIRMATIONS = {
  "omarchy:system.shutdown": { title: "Oprire", message: "Sigur vrei să oprești calculatorul?", primary: "Oprește" },
  "omarchy:system.reboot": { title: "Repornire", message: "Sigur vrei să repornești calculatorul?", primary: "Repornește" },
  "omarchy:system.logout": { title: "Deconectare", message: "Sigur vrei să te deconectezi?", primary: "Deconectare" }
}

function confirmationFor(id, action) {
  var c = action === "open" ? CONFIRMATIONS[id] : null
  if (action === "delete-all-entries") c = { title: "Șterge tot istoricul", message: "Această acțiune elimină toate calculele salvate din Istoric Calculator.", primary: "Șterge tot" }
  return c ? { title: c.title, message: c.message, primary: c.primary, destructive: true } : null
}

// The About panel (Ctrl+Shift+K, ref 04 §2.5 toggleAboutPanel): what a row
// is and where it comes from, as label/value pairs. [I]
function aboutFor(c, nowMs) {
  var rows = []
  function add(label, value) {
    if (value !== undefined && value !== null && String(value) !== "") rows.push({ label: label, value: String(value) })
  }
  if (c.kind === "calculator") {
    add("Întrebare", c.calcInput)
    add("Răspuns", c.calcResult)
    add("Tip", c.calcResultCaption)
    return rows
  }
  if (c.kind === "calculator-history") {
    add("Întrebare", c.subtitle)
    add("Răspuns", c.title)
    add("Salvat", c.typeLabel)
    return rows
  }
  add("Titlu", c.title)
  add("Tip", c.typeLabel)
  if (c.kind !== "fallback") add("Locație", c.subtitle)
  add("ID", c.id)
  if (c.kind === "app") add("Intrare Desktop", c.appId + ".desktop")
  if (c.kind === "omarchy-action") add("Comandă", c.action)
  if (c.kind === "omarchy-link") add("Deschide", c.target)
  if (c.kind === "script") { add("Script", c.script.path); add("Mod", c.script.mode) }
  add("URL", c.url || (c.run && c.run.url))
  add("Argumente", (c.arguments || []).map(function(a) { return a.name + (a.required ? "" : " (opțional)") }).join(", "))
  add("Cuvinte cheie", (c.keywords || []).join(", "))
  add("Alias", c.alias)
  if (typeof c.favoriteOrder === "number") add("Favorit", "#" + (c.favoriteOrder + 1))
  if (c.openedAt) add("Ultima deschidere", relativeTime(c.openedAt, nowMs))
  if (c.frecency > 1) add("Frecvență", Math.round(c.frecency * 10) / 10)
  return rows
}

if (typeof module !== "undefined") {
  module.exports = {
    SUGGESTIONS_LIMIT: SUGGESTIONS_LIMIT,
    FALLBACKS: FALLBACKS,
    BUILTINS: BUILTINS,
    FILTERS: FILTERS,
    fillArguments: fillArguments,
    missingArgument: missingArgument,
    confirmationFor: confirmationFor,
    aboutFor: aboutFor,
    appCandidate: appCandidate,
    appWindowKeys: appWindowKeys,
    windowClassKeys: windowClassKeys,
    findAppWindow: findAppWindow,
    menuCandidate: menuCandidate,
    menuCandidates: menuCandidates,
    builtinCandidate: builtinCandidate,
    CALCULATOR_ID: CALCULATOR_ID,
    calculatorCandidate: calculatorCandidate,
    historyCandidate: historyCandidate,
    historySections: historySections,
    decorate: decorate,
    rootSections: rootSections,
    submenuSections: submenuSections,
    actionsFor: actionsFor,
    reorderFavorites: reorderFavorites,
    fallbackUrl: fallbackUrl
  }
}
