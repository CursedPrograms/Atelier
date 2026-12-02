// Atelier store - makes the licence key pair once. Keep signing-key.pem secret (it goes in Netlify's SIGNING_KEY);
// the public key it prints goes in launcher/src/store.cpp PUBLIC_KEY. A new pair invalidates every licence already
// given out, so only run this again if the private key leaked.
//   node make-keys.mjs <folder outside the repo>
import crypto from "node:crypto";
import fs from "node:fs";
import path from "node:path";

const dir = process.argv[2];
if (!dir) { console.error("usage: node make-keys.mjs <folder outside the repo>"); process.exit(1); }
const { privateKey, publicKey } = crypto.generateKeyPairSync("ec", { namedCurve: "P-256" });
fs.mkdirSync(dir, { recursive: true });
fs.writeFileSync(path.join(dir, "signing-key.pem"), privateKey.export({ type: "pkcs8", format: "pem" }));
const jwk = publicKey.export({ format: "jwk" });
const hex = (b) => Buffer.from(b, "base64url").toString("hex");
console.log("PUBLIC_KEY for store.cpp:", hex(jwk.x) + hex(jwk.y));
