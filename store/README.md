# Atelier store

The paid Atelier apps are sold on itch.io, one by one or all together as **the Atelier pack**. The launcher
unlocks what a buyer owns:

1. The buyer buys an app (or the pack) on itch.io.
2. In the launcher they press **Activate** (or File > Activate a purchase...) and paste their itch.io download
   key, or the whole address of the download page itch.io gave them (`.../download/<key>`).
3. The launcher asks this server (`/activate?key=...`). The server asks itch.io which Atelier product the key
   belongs to and answers with licences signed by Cursed Entertainment.
4. The launcher checks the signatures with its built-in public key and keeps them in
   `%LOCALAPPDATA%\Programs\Atelier\licences.json`. After that it works offline.

A `suite` licence (the pack) unlocks every app. Apps without a `price` in `atelier.json` stay free.

## Opening the store

1. **itch.io:** make one project per paid app and one for the pack ("Atelier"), each with a price, and upload
   each app's release zip. Note each project's game id: Edit game > the number in the address.
2. **API key:** itch.io > Settings > API keys > Generate.
3. **Netlify:** make a new site from this `store` folder. Set these environment variables:
   - `ITCH_API_KEY`: the API key.
   - `SIGNING_KEY`: the contents of `signing-key.pem`. Keep that file outside the repo; it's in
     `D:\cc\Atelier-store-secrets`.
   - `ITCH_PRODUCTS`: `{"suite": <pack id>, "Chimera": <id>, "Demiurge": <id>, ...}`.
4. **atelier.json:** add the store and the prices. The launcher reads them on its next start, so no new
   launcher is needed:

```json
"store": { "activate": "https://<your-site>.netlify.app/activate",
           "itch": "https://<you>.itch.io/atelier", "price": "$29" },
"apps": [ { "name": "Chimera", "itch": "https://<you>.itch.io/chimera", "price": "$9", ... } ]
```

## Tools

- `node make-keys.mjs <folder outside the repo>`: a new key pair. Only run it if the private key leaks: every
  licence already given out stops working, and `PUBLIC_KEY` in `launcher/src/store.cpp` has to change.
- `node sign.mjs <signing-key.pem> Chimera [suite ...]`: a licence by hand (a gift, a press copy, a test).
  The output is a `licences.json` the launcher reads.

Test the launcher without the store: `Atelier --licences file.json --catalog test-catalog.json --unlock`.
