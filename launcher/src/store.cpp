// Atelier launcher - the store (see store.h)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "store.h"
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <set>
#include <sstream>
#include "http.h"
#include "json.h"
#include "suite.h"
#pragma comment(lib, "bcrypt.lib")

namespace fs = std::filesystem;

namespace Store {

// Cursed Entertainment's licence key (P-256, X then Y). The private half signs on the activation server only.
static const char* PUBLIC_KEY =
    "93302f30efdfde9015fc8e91fb2b0480694c4be6d430cf7c552dce6bac0ab69a"
    "e65058f3d27a415b75b320ffbf76329131db6ca8ba6e96506f2a7b07f28de46f";

static std::mutex mtx;
static std::string activate_;
static Offer suite_;
static std::string file_;
struct Licence { std::string product, payload, sig; };
static std::vector<Licence> licences;

static bool unhex(const std::string& h, std::vector<uint8_t>& out) {
    if (h.size() % 2) return false;
    out.clear();
    for (size_t i = 0; i < h.size(); i += 2) {
        auto d = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
        const int a = d(h[i]), b = d(h[i + 1]);
        if (a < 0 || b < 0) return false;
        out.push_back((uint8_t)(a * 16 + b));
    }
    return true;
}

bool verify(const std::string& payload, const std::string& sigHex) {
    std::vector<uint8_t> key, sig;
    if (!unhex(PUBLIC_KEY, key) || key.size() != 64 || !unhex(sigHex, sig) || sig.size() != 64) return false;
    // SHA-256 of the payload
    uint8_t hash[32];
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)payload.data(), (ULONG)payload.size(), hash, 32) != 0) return false;
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) != 0) return false;
    std::vector<uint8_t> blob(sizeof(BCRYPT_ECCKEY_BLOB) + 64);
    auto* hdr = (BCRYPT_ECCKEY_BLOB*)blob.data();
    hdr->dwMagic = BCRYPT_ECDSA_PUBLIC_P256_MAGIC; hdr->cbKey = 32;
    memcpy(blob.data() + sizeof(BCRYPT_ECCKEY_BLOB), key.data(), 64);
    BCRYPT_KEY_HANDLE k = nullptr;
    bool ok = false;
    if (BCryptImportKeyPair(alg, nullptr, BCRYPT_ECCPUBLIC_BLOB, &k, blob.data(), (ULONG)blob.size(), 0) == 0) {
        ok = BCryptVerifySignature(k, nullptr, hash, 32, sig.data(), 64, 0) == 0;
        BCryptDestroyKey(k);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

// "atelier1|<product>|<key hash>|<date>": the product, or "" when the payload isn't one
static std::string productOf(const std::string& payload) {
    if (payload.rfind("atelier1|", 0) != 0) return "";
    const size_t a = 9, b = payload.find('|', a);
    return b == std::string::npos ? "" : payload.substr(a, b - a);
}

void configure(const std::string& url, const Offer& s) {
    std::lock_guard<std::mutex> g(mtx);
    if (!url.empty()) activate_ = url;
    if (!s.itch.empty()) suite_.itch = s.itch;
    if (!s.price.empty()) suite_.price = s.price;
}
Offer suite() { std::lock_guard<std::mutex> g(mtx); return suite_; }
std::string activateUrl() { std::lock_guard<std::mutex> g(mtx); return activate_; }

static std::string path() { return file_.empty() ? (fs::u8path(Suite::dataDir()) / "licences.json").u8string() : file_; }

static void save() {   // under mtx
    std::ostringstream o;
    o << "{\n  \"licences\": [";
    for (size_t i = 0; i < licences.size(); ++i)
        o << (i ? "," : "") << "\n    {\"payload\": " << Json::quote(licences[i].payload) << ", \"sig\": " << Json::quote(licences[i].sig) << "}";
    o << "\n  ]\n}\n";
    std::error_code ec;
    fs::create_directories(fs::u8path(path()).parent_path(), ec);
    std::ofstream(fs::u8path(path()), std::ios::binary) << o.str();
}

static bool addLicence(const std::string& payload, const std::string& sig) {   // under mtx
    const std::string p = productOf(payload);
    if (p.empty() || !verify(payload, sig)) return false;
    for (const auto& l : licences) if (l.payload == payload) return true;
    licences.push_back({p, payload, sig});
    return true;
}

void load(const std::string& file) {
    std::lock_guard<std::mutex> g(mtx);
    if (!file.empty()) file_ = file;
    licences.clear();
    std::ifstream in(fs::u8path(path()), std::ios::binary);
    if (!in) return;
    std::stringstream ss; ss << in.rdbuf();
    Json::Value v;
    if (!Json::parse(ss.str(), v) || !v["licences"].isArray()) return;
    for (const auto& e : v["licences"].items) addLicence(e["payload"].str(), e["sig"].str());
}

bool ownsSuite() {
    std::lock_guard<std::mutex> g(mtx);
    for (const auto& l : licences) if (l.product == "suite") return true;
    return false;
}

bool owns(const std::string& product) {
    std::lock_guard<std::mutex> g(mtx);
    for (const auto& l : licences) if (l.product == "suite" || l.product == product) return true;
    return false;
}

std::vector<std::string> owned() {
    std::lock_guard<std::mutex> g(mtx);
    std::set<std::string> s;
    for (const auto& l : licences) s.insert(l.product);
    return {s.begin(), s.end()};
}

std::string keyFrom(const std::string& in) {
    std::string s;
    for (char c : in) if (!isspace((unsigned char)c)) s += c;
    const size_t d = s.find("/download/");
    if (d != std::string::npos) s = s.substr(d + 10);
    const size_t end = s.find_first_of("/?#");
    if (end != std::string::npos) s = s.substr(0, end);
    // keys are letters, digits, '-' and '_'
    if (s.empty() || s.size() > 128 || !std::all_of(s.begin(), s.end(), [](char c) { return isalnum((unsigned char)c) || c == '-' || c == '_'; })) return "";
    return s;
}

bool activate(const std::string& keyOrUrl, std::vector<std::string>& got, std::string& err) {
    got.clear();
    const std::string key = keyFrom(keyOrUrl);
    if (key.empty()) { err = "That isn't an itch.io download key."; return false; }
    const std::string url = activateUrl();
    if (url.empty()) { err = "The store isn't open yet."; return false; }
    std::string body; int status = 0, unused = 0; (void)unused;
    Http::get(url + (url.find('?') == std::string::npos ? "?key=" : "&key=") + key, body, status, &err);
    Json::Value v;
    if (status == 0) return false;
    if (!Json::parse(body, v)) { err = "The store's answer made no sense."; return false; }
    if (status != 200 || !v["licences"].isArray()) { err = v["error"].str("The store didn't accept that key."); return false; }
    std::lock_guard<std::mutex> g(mtx);
    for (const auto& e : v["licences"].items)
        if (addLicence(e["payload"].str(), e["sig"].str())) got.push_back(productOf(e["payload"].str()));
    if (got.empty()) { err = "That key didn't unlock anything."; return false; }
    save();
    return true;
}

}  // namespace Store
