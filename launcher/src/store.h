// Atelier launcher - the store: paid apps are sold on itch.io, one by one or all together as the Atelier pack.
//
// A buyer pastes their itch.io download key (or the whole download page address, which ends in it). The launcher
// asks the activation server (atelier.json "store.activate"), which checks the key with itch.io and answers with
// licences signed by Cursed Entertainment (ECDSA P-256). The launcher keeps them in
// %LOCALAPPDATA%\Programs\Atelier\licences.json and checks the signatures itself, so it works offline afterwards.
// A "suite" licence unlocks every app. Apps without a price in the catalog are free.
#pragma once
#include <string>
#include <vector>

namespace Store {

struct Offer {
    std::string itch;    // the itch.io page
    std::string price;   // as shown ("$9")
};

void configure(const std::string& activateUrl, const Offer& suite);   // from atelier.json's "store"
Offer suite();
std::string activateUrl();

void load(const std::string& file = "");   // the saved licences ("" : the usual place)
bool owns(const std::string& product);     // the app's own licence, or the suite's
bool ownsSuite();
std::vector<std::string> owned();          // the products this PC has licences for

// asks the server about a key (or a download page address); on success the new licences are kept.
// Blocking: call it from a thread. got: the products it unlocked.
bool activate(const std::string& keyOrUrl, std::vector<std::string>& got, std::string& err);

std::string keyFrom(const std::string& keyOrUrl);   // the key out of "https://x.itch.io/y/download/KEY"

// one signed licence line, checked against the built-in public key
bool verify(const std::string& payload, const std::string& sigHex);

}  // namespace Store
