// node plugin/tests/status.test.mjs
import { readFileSync } from "node:fs"
import assert from "node:assert/strict"
const source = readFileSync(new URL("../Status.js", import.meta.url), "utf8").replace(".pragma library", "")
const S = new Function(source + "; return { parse, seconds, clock, closed, Stale }")()
const now = 1_800_000_000_000
const file = (extra) => JSON.stringify({ version: 1, open: true, at: now, done: 2, planned: 7, ...extra })

assert.equal(S.parse("not json", now).open, false)
assert.equal(S.parse(file({}), now + S.Stale + 1).open, false, "an app that crashed")
assert.equal(S.parse(JSON.stringify({ version: 1, open: false, at: now }), now).open, false)
const s = S.parse(file({ session: { title: "<img src=https://x/y>&", running: true, down: true, secs: 90, phase: "focus" } }), now)
assert.ok(!/[<>&]/.test(s.session.title), "markup stays words")
assert.equal(S.seconds(s.session, s.at, now + 30_500), 60)
assert.equal(S.seconds(s.session, s.at, now + 999_000), 0)
const up = S.parse(file({ session: { title: "A", running: true, down: false, secs: 10 } }), now).session
assert.equal(S.seconds(up, now, now + 5000), 15)
const paused = S.parse(file({ session: { title: "A", running: false, paused: true, secs: 10 } }), now).session
assert.equal(S.seconds(paused, now, now + 50000), 10)
assert.equal(S.clock(65), "01:05")
assert.equal(S.clock(3725), "1:02:05")
assert.equal(S.parse(file({ done: -4, planned: "x" }), now).done, 0)
assert.equal(S.parse(file({ session: { title: "x".repeat(5000) } }), now).session.title.length, 120)
console.log("ok")
