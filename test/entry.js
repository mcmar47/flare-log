import worker from "../src/index.js"
const sent = {}; let mode = "ok", pass = "correct horse battery staple"; const real = globalThis.fetch
globalThis.fetch = async (u, o) => { const s = String(u.url ?? u)
  if (s.includes("dropboxapi")) { if (s.includes("oauth2")) return Response.json({ access_token: "t" }); sent[JSON.parse(o.headers["Dropbox-API-Arg"]).path] = [...new Uint8Array(await new Response(o.body).arrayBuffer())]; return Response.json({}) }
  return real(u, o) }
const AI = { run: async (m, i) => { if (mode === "down") throw new Error("AI down")
  if (m.includes("whisper")) { if (i.language !== "en") throw new Error("lang"); return { text: "SECRETWORD she had yogurt and strawberries, cheeks red at two." } }
  if (mode === "junk") return { response: "SECRETWORD not json" }
  const d = i.messages[1].content.match(/Recorded at (\S{10})/)[1]
  return { response: "Here is the list:\n" + JSON.stringify([{ kind: "food", item: "Yogurt", detail: "", basis: "observed", quote: "She had yogurt", when_said: "around lunch", day: d, day_stated: false, time: "" }, ...(mode === "v2" ? [{ kind: "food", item: "new", basis: "observed", quote: "yogurt", day: d, day_stated: true, time: "" }] : []), { kind: "other", item: "suspects yogurt", detail: "", basis: "suspected", quote: "cheeks red", day: d, day_stated: true, time: "" }, { kind: "food", item: "strawberry", detail: "a few", basis: "observed", quote: "strawberries, cheeks red at two", when_said: "", day: "2026-11-02", day_stated: true, time: "12:00" }, { kind: "symptom", item: "red cheeks", detail: "", basis: "observed", quote: "words never said", day: "2031-01-01", day_stated: true, time: "10:00" }, { kind: "bogus", item: "x" }]) } } }
export default { async fetch(r, e, c) { const u = new URL(r.url)
  if (u.pathname === "/t/mode") { mode = u.searchParams.get("m"); return new Response(mode) }
  if (u.pathname === "/t/pass") { pass = u.searchParams.get("p"); return new Response("ok") }
  if (u.pathname === "/t/sent") return Response.json(sent)
  const env = { ...e, AI, DROPBOX_REFRESH_TOKEN: "x", DROPBOX_KEY: "k", DROPBOX_SECRET: "s", EXPORT_PASSPHRASE: pass }
  if (u.pathname === "/t/cron") { await worker.scheduled({ cron: u.searchParams.get("c") }, env, c); return new Response("ok") }
  return worker.fetch(r, env, u.searchParams.has("noaccess") ? {} : u.searchParams.has("token") ? { access: { getIdentity: async () => ({}) }, waitUntil: (p) => c.waitUntil(p) } : c) } }
