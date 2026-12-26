# Flare log

A private voice log for two parents. Runs in one Cloudflare account. The plan document explains why it is built this way.

## Set up (about an hour)

You need Node.js 22 or later and a Cloudflare account that the parents own.

1. In this folder: `npm install`, then `npx wrangler login`.
2. `npx wrangler d1 create flare-log --jurisdiction eu`. Copy the `database_id` it prints into `wrangler.jsonc`.
3. `npx wrangler r2 bucket create flare-log --jurisdiction eu` (the dashboard asks you to turn on R2 first).
   Both commands keep stored data in the EU. This can't be changed later. Outside Europe, leave off `--jurisdiction eu` in
   both and delete `"jurisdiction": "eu"` from `wrangler.jsonc`. The AI step may still run elsewhere.
4. In `wrangler.jsonc`, set `TIMEZONE`, `LANGUAGE` (the one you speak in notes), `LATITUDE`, `LONGITUDE` (one decimal place) and `PEOPLE` (both sign-in emails, lowercase).
5. `npm run setup-db`, then `npm run deploy`. It prints the address. The page refuses everyone until step 6.
6. Cloudflare dashboard > Workers & Pages > flare-log > Access > Protect this Worker behind Access > All traffic.
   Allow only the two email addresses, with one-time PIN sign-in and a one-month session.
7. Open the address on each phone, sign in, allow the microphone, and add it to the home screen.

## Each day

- Record and put the phone down. Checking the entries is optional and can wait.
- Score skin, itching and sleep from 0 to 3, on good days too. Tap a score again to clear it.
- Under "How was today?", answer Yes to the two "Did you log" questions only if every food, or every treatment, illness,
  clothing, surroundings and sleep are too. Both are optional. They let a later analysis tell "didn't happen" from
  "nobody logged it".

## Improving the AI later

Change `LLM`, `WHISPER` or `PROMPT` in `src/index.js`, change `METHOD` too, and deploy. The page then offers to sort older notes
again, five at a time. Every earlier result is kept in the `runs` table, and entries a parent saved stay the ones shown. To transcribe
one recording afresh as well, send `POST /api/notes/ID/retry?audio`. `GET /api/notes/ID/runs` lists every result for a note.

## Encrypted Dropbox export (optional)

1. At dropbox.com/developers/apps, create an app with "App folder" access and the `files.content.write` permission.
2. Open `https://www.dropbox.com/oauth2/authorize?client_id=APP_KEY&response_type=code&token_access_type=offline` and approve it.
3. Trade the code for a refresh token:
   `curl https://api.dropboxapi.com/oauth2/token -d code=CODE -d grant_type=authorization_code -u APP_KEY:APP_SECRET`
4. Save each secret: `npx wrangler secret put DROPBOX_KEY`, then `DROPBOX_SECRET`, then `DROPBOX_REFRESH_TOKEN`.
5. Choose a passphrase of 20 characters or more and save it with `npx wrangler secret put EXPORT_PASSPHRASE`. Keep it in a
   password manager both parents can open. If it is lost, the Dropbox copies can't be opened. Nothing is copied without it.
6. Press "Export now" on the page.

## Missed-export alert (optional)

Create a weekly check at healthchecks.io, then `npx wrangler secret put HEALTHCHECK_URL` with its ping address.

To read the files, open `unlock.html` from the Dropbox folder in a browser on a computer, pick the `.locked` files and enter the
passphrase. It works without this app. Files downloaded from the app's own page are not encrypted.

## Recorder button (optional, experimental)

`recorder/` is firmware for a $15 push-button box that adds voice notes without a phone. See `recorder/README.md`.

## Tested so far

Locally, with stand-ins for Cloudflare's AI and for Dropbox: saving, retries, editing, scores, sorting old notes again, encryption and
unlocking, sign-in refusal on every address, no note text in the logs, and recording in desktop Chrome.
On Cloudflare, with computer-voiced notes: real transcription and sorting. Brand names can be misheard ("Epaderm" became "Epiderm").
NOT yet tested: real voices and phones, languages other than English, real Dropbox, Cloudflare Access, and R2 with the EU setting.
