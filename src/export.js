// Builds the full export, and copies it to Dropbox, encrypted, if that is set up.
import unlock from "./unlock.html"

const cell = (v) => {
  let s = v == null ? "" : String(v)
  if (typeof v === "string" && /^[=+\-@\t\r]/.test(s)) s = "'" + s // stops a spreadsheet running it as a formula
  return /[",\n\r]/.test(s) ? `"${s.replaceAll('"', '""')}"` : s
}
const csv = (cols, rows) => [cols, ...rows.map((r) => cols.map((c) => r[c]))].map((r) => r.map(cell).join(",")).join("\n") + "\n"
const nextDay = (d) => new Date(Date.parse(d) + 864e5).toISOString().slice(0, 10)
const KINDS = ["food", "symptom", "environment", "treatment", "sleep", "illness", "other"]
const SCORES = ["skin", "itch", "sleep"]
const WEATHER = ["temp_max_c", "temp_min_c", "humidity_pct", "dew_point_c", "pm2_5", "us_aqi_max", "pollen_tree", "pollen_grass", "pollen_weed"]

export async function exportFiles(env) {
  const all = async (sql) => (await env.DB.prepare(sql).all()).results
  const notes = await all("SELECT id,recorded_at,person,transcript,status,reviewed,current_run,audio_key FROM notes ORDER BY recorded_at")
  const entries = await all("SELECT * FROM entries ORDER BY day,time,id")
  const days = await all("SELECT * FROM days ORDER BY date")
  const weather = await all("SELECT * FROM weather ORDER BY date")
  const runs = await all("SELECT * FROM runs ORDER BY made_at")
  const shown = new Set(notes.map((n) => n.current_run)), current = entries.filter((e) => shown.has(e.run_id))
  const recorded = new Map(notes.map((n) => [n.id, n]))
  for (const e of current) { e.recorded_at = recorded.get(e.note_id).recorded_at; e.person = recorded.get(e.note_id).person; e.checked_by_parent = recorded.get(e.note_id).reviewed }
  const daily = dailyRows(current, days, weather)
  return {
    "daily.csv": csv(["date", ...SCORES.map((s) => `${s}_score`), "food_complete", "other_complete", "food_logged", "first_logged_food",
      ...KINDS.slice(1).map((k) => `${k}_logged`), ...WEATHER], daily),
    "entries.csv": csv(["day", "time", "when_said", "day_stated", "kind", "item", "detail", "basis", "quote", "recorded_at", "person", "checked_by_parent", "note_id"], current),
    "notes.csv": csv(["recorded_at", "person", "transcript", "status", "reviewed", "audio_key", "id"], notes),
    "everything.json": JSON.stringify({ notes, runs, entries, days, weather }, null, 1),
  }
}

// One row for every calendar day, so gaps show up as gaps. It lists only what a parent observed: suspicions, the AI's
// own readings and entries with no known day are only in entries.csv. An empty cell means nothing was logged, not "no".
export function dailyRows(entries, days, weather) {
  const byDay = Map.groupBy(entries.filter((e) => e.day && e.basis === "observed"), (e) => e.day)
  const dates = [...byDay.keys(), ...days.map((d) => d.date)].sort()
  if (!dates.length) return []
  const scored = new Map(days.map((d) => [d.date, d])), sky = new Map(weather.map((w) => [w.date, w]))
  const rows = [], eaten = new Set()
  for (let date = dates[0]; date <= dates.at(-1); date = nextDay(date)) {
    const d = scored.get(date), row = { ...sky.get(date), date, food_complete: d?.food_complete ?? 0, other_complete: d?.other_complete ?? 0 }
    for (const s of SCORES) row[`${s}_score`] = d?.[s] ?? null
    row.items = Object.fromEntries(KINDS.map((k) => [k, new Set((byDay.get(date) ?? []).filter((e) => e.kind === k).map((e) => e.item))]))
    for (const k of KINDS) row[`${k}_logged`] = [...row.items[k]].join("; ")
    row.first_logged_food = [...row.items.food].filter((f) => !eaten.has(f)).join("; ")
    row.items.food.forEach((f) => eaten.add(f))
    rows.push(row)
  }
  return rows
}

// File layout: "FLARE1", 16 bytes of salt, 12 bytes of IV, then AES-256-GCM. The key is PBKDF2-SHA-256 of the
// passphrase, 100,000 rounds. unlock.html opens these files without this app or Cloudflare.
export async function makeLocker(passphrase) {
  if ((passphrase ?? "").length < 20) throw new Error("Set EXPORT_PASSPHRASE (20 characters or more) first")
  const salt = crypto.getRandomValues(new Uint8Array(16))
  const base = await crypto.subtle.importKey("raw", new TextEncoder().encode(passphrase), "PBKDF2", false, ["deriveKey"])
  const key = await crypto.subtle.deriveKey({ name: "PBKDF2", hash: "SHA-256", salt, iterations: 100_000 }, base, { name: "AES-GCM", length: 256 }, false, ["encrypt"])
  return async (body) => {
    const iv = crypto.getRandomValues(new Uint8Array(12)), plain = typeof body === "string" ? new TextEncoder().encode(body) : body
    return new Blob([new TextEncoder().encode("FLARE1"), salt, iv, await crypto.subtle.encrypt({ name: "AES-GCM", iv }, key, plain)]).arrayBuffer()
  }
}

export async function runExport(env) {
  const ran_at = new Date().toISOString()
  let ok = 1, message
  try {
    const files = await exportFiles(env)
    for (const [name, body] of Object.entries(files)) await env.FILES.put(`exports/${ran_at.slice(0, 10)}/${name}`, body)
    message = "Saved in Cloudflare"
    if (env.DROPBOX_REFRESH_TOKEN) message = await toDropbox(env, ran_at.slice(0, 10), files)
    if (env.HEALTHCHECK_URL) await fetch(env.HEALTHCHECK_URL) // no ping = they get an email; no data is sent
  } catch (err) { ok = 0; message = String(err.message).slice(0, 200) }
  await env.DB.prepare("INSERT OR REPLACE INTO exports VALUES (?,?,?)").bind(ran_at, ok, message).run()
  return { ran_at, ok, message }
}

async function toDropbox(env, date, files) {
  const lock = await makeLocker(env.EXPORT_PASSPHRASE) // without a passphrase nothing is copied
  const auth = await fetch("https://api.dropboxapi.com/oauth2/token", { method: "POST", body: new URLSearchParams({
    grant_type: "refresh_token", refresh_token: env.DROPBOX_REFRESH_TOKEN, client_id: env.DROPBOX_KEY, client_secret: env.DROPBOX_SECRET }) })
  if (!auth.ok) throw new Error(`Dropbox sign-in failed (${auth.status})`)
  const { access_token } = await auth.json()
  const put = async (path, body) => {
    const r = await fetch("https://content.dropboxapi.com/2/files/upload", { method: "POST", body, headers: {
      Authorization: `Bearer ${access_token}`, "Content-Type": "application/octet-stream",
      "Dropbox-API-Arg": JSON.stringify({ path, mode: "overwrite", mute: true }) } })
    if (!r.ok) throw new Error(`Dropbox upload failed (${r.status})`)
  }
  await put("/unlock.html", unlock) // the tool that opens the files; it holds no data
  for (const [name, body] of Object.entries(files)) await put(`/${date}/${name}.locked`, await lock(body))
  // Recordings never change, so each is copied once. Any left over go in the next run.
  const { results } = await env.DB.prepare("SELECT id,audio_key FROM notes WHERE audio_key IS NOT NULL AND audio_exported=0 ORDER BY recorded_at LIMIT 300").all()
  for (const n of results) {
    const file = await env.FILES.get(n.audio_key)
    if (!file) continue
    await put(`/${n.audio_key}.locked`, await lock(await file.arrayBuffer()))
    await env.DB.prepare("UPDATE notes SET audio_exported=1 WHERE id=?").bind(n.id).run()
  }
  return `Copied to Dropbox, encrypted, with ${results.length} new recordings`
}
