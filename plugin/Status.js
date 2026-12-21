.pragma library

// The file Omastudy writes, read with suspicion: it may be old, half there or
// not Omastudy's at all.
var Stale = 150000  // the app rewrites it every minute while open

// The bar's tooltip may read markup: a title like "<img src=...>" must stay
// words, so the brackets become look-alikes.
function text(value, most) {
  if (typeof value !== "string") return ""
  return value.replace(/[\u0000-\u001f]/g, " ").replace(/</g, "\u2039").replace(/>/g, "\u203a").replace(/&/g, "\uff06").slice(0, most || 120)
}

function count(value) {
  return typeof value === "number" && isFinite(value) && value >= 0 ? Math.min(Math.floor(value), 100000) : 0
}

function closed() { return { open: false, done: 0, planned: 0, session: null, next: null, at: 0 } }

function parse(raw, now) {
  var data
  try { data = JSON.parse(raw) } catch (e) { return closed() }
  if (!data || data.version !== 1 || data.open !== true || typeof data.at !== "number" || now - data.at > Stale)
    return closed()
  var out = { open: true, done: count(data.done), planned: count(data.planned), session: null, next: null, at: data.at }
  var s = data.session
  if (s && typeof s === "object")
    out.session = { title: text(s.title), subject: text(s.subject), kind: text(s.kind, 40), phase: text(s.phase, 20),
                    paused: s.paused === true, running: s.running === true, down: s.down === true,
                    secs: count(s.secs), focus: count(s.focus), of: count(s.of) }
  var n = data.next
  if (n && typeof n === "object" && text(n.title))
    out.next = { title: text(n.title), kind: text(n.kind, 40), detail: text(n.detail) }
  return out
}

function catalog(language) { return /^pt\b/i.test(language) ? "pt" : "en" }

function words(raw) {
  try { return JSON.parse(raw) || {} } catch (e) { return {} }
}

// Both languages count alike here: one, or more than one.
function word(all, key, count) {
  var value = all[key]
  if (value && typeof value === "object") value = count === 1 ? value.one : value.other
  return typeof value === "string" ? value : key
}

// The seconds shown now: a countdown goes down, a stopwatch up, a pause stays.
function seconds(session, at, now) {
  if (!session) return 0
  if (!session.running) return session.secs
  var gone = Math.max(0, Math.floor((now - at) / 1000))
  return session.down ? Math.max(0, session.secs - gone) : session.secs + gone
}

function clock(secs) {
  var h = Math.floor(secs / 3600), m = Math.floor(secs % 3600 / 60), s = secs % 60
  function two(n) { return n < 10 ? "0" + n : String(n) }
  return h > 0 ? h + ":" + two(m) + ":" + two(s) : two(m) + ":" + two(s)
}
