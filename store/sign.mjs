// Atelier store - signs a licence by hand (a gift, a refund swap, a test): prints a licences.json the launcher reads.
//   node sign.mjs <signing-key.pem> <product|suite> [more products...]
import crypto from "node:crypto";
import fs from "node:fs";

const [pem, ...products] = process.argv.slice(2);
if (!pem || !products.length) { console.error("usage: node sign.mjs <signing-key.pem> <product|suite> ..."); process.exit(1); }
const key = fs.readFileSync(pem, "utf8");
const date = new Date().toISOString().slice(0, 10);
const tag = crypto.randomBytes(8).toString("hex");
const licences = products.map((product) => {
    const payload = `atelier1|${product}|${tag}|${date}`;
    return { payload, sig: crypto.sign("sha256", Buffer.from(payload), { key, dsaEncoding: "ieee-p1363" }).toString("hex") };
});
console.log(JSON.stringify({ licences }, null, 2));
