// Atelier store - activation. The launcher sends an itch.io download key; this asks itch.io which Atelier product
// the key belongs to and answers with licences signed by Cursed Entertainment (ECDSA P-256, SHA-256, r||s in hex).
// The launcher checks the signatures with the public key built into it.
//
// Netlify environment variables (never in the repo):
//   ITCH_API_KEY    an itch.io API key of the account that sells Atelier (itch.io > Settings > API keys)
//   SIGNING_KEY     the private key, PEM (signing-key.pem from make-keys.mjs)
//   ITCH_PRODUCTS   which itch.io game id is which product, JSON: {"suite": 1234567, "Chimera": 2345678, ...}
//                   "suite" is the Atelier pack: it unlocks every app.
import crypto from "node:crypto";

const json = (status, body) => new Response(JSON.stringify(body), {
    status, headers: { "content-type": "application/json", "cache-control": "no-store" },
});

async function ownsGame(apiKey, gameId, key) {
    const url = `https://itch.io/api/1/${apiKey}/game/${gameId}/download_keys?download_key=${encodeURIComponent(key)}`;
    const r = await fetch(url);
    if (!r.ok) return false;
    const v = await r.json().catch(() => ({}));
    return !!(v && v.download_key && !v.download_key.revoked);
}

export default async (req) => {
    const key = (new URL(req.url).searchParams.get("key") || "").trim();
    if (!/^[A-Za-z0-9_-]{8,128}$/.test(key)) return json(400, { error: "That isn't an itch.io download key." });
    const apiKey = process.env.ITCH_API_KEY, signing = process.env.SIGNING_KEY;
    let products;
    try { products = JSON.parse(process.env.ITCH_PRODUCTS || "{}"); } catch { products = {}; }
    if (!apiKey || !signing || !Object.keys(products).length) return json(503, { error: "The store isn't open yet." });

    const owned = [];
    await Promise.all(Object.entries(products).map(async ([product, gameId]) => {
        try { if (await ownsGame(apiKey, gameId, key)) owned.push(product); } catch { /* itch.io didn't answer for this one */ }
    }));
    if (!owned.length) return json(404, { error: "itch.io doesn't know that key for any Atelier app." });

    // the key itself never goes in a licence: a short hash of it, to tell licences apart
    const keyHash = crypto.createHash("sha256").update(key).digest("hex").slice(0, 16);
    const date = new Date().toISOString().slice(0, 10);
    const licences = owned.sort().map((product) => {
        const payload = `atelier1|${product}|${keyHash}|${date}`;
        const sig = crypto.sign("sha256", Buffer.from(payload), { key: signing, dsaEncoding: "ieee-p1363" }).toString("hex");
        return { payload, sig };
    });
    return json(200, { licences });
};

export const config = { path: "/activate" };
