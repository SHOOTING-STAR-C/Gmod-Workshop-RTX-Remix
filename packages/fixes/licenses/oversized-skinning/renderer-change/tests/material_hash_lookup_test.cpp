#include "../source/material_hash_lookup.h"
#include <cstdlib>
#include <iostream>
#include <map>
#include <random>
#include <set>

static void Check(bool value, const char* message) {
    if (!value) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}

int main() {
    MaterialHashLookup index;
    const auto emptyRevision = index.Revision();
    index.Observe("owned", 1, 0);
    Check(index.Revision() == emptyRevision, "unresolved observation is not an owner");
    index.Observe("owned", 1, 17);
    const auto ownedRevision = index.Revision();
    for (int n = 0; n < 1000; ++n) index.Observe("owned", 1, 17);
    Check(index.Revision() == ownedRevision, "repeated binds leave revision stable");
    index.Observe("owned", 2, 17);
    Check(index.Revision() == ownedRevision, "second variant is still one owner");
    index.Observe("foreign_stage1", 1, 17);
    Check(index.Revision() != ownedRevision, "late owner invalidates cached exclusivity");
    Check(index.Find(17) == std::vector<std::string>({"foreign_stage1", "owned"}),
        "all-stage owners are sorted and unique");
    index.Observe("owned", 1, 18);
    Check(index.Find(17).size() == 2, "other animation variant retains old hash owner");
    index.RemoveMaterial("foreign_stage1");
    Check(index.Find(17) == std::vector<std::string>({"owned"}), "invalidation removes foreign owner");
    index.RemoveMaterial("owned");
    Check(index.Find(17).empty() && index.Find(18).empty(), "invalidation removes all owner variants");
    const auto invalidatedRevision = index.Revision();
    index.RemoveMaterial("missing");
    Check(index.Revision() == invalidatedRevision, "missing invalidation is idempotent");
    index.Clear();
    Check(index.Revision() != invalidatedRevision, "empty cache reset invalidates old map revision");
    index.Observe("reused_pointer", 1, 19);
    Check(index.Find(17).empty() && index.Find(19).size() == 1,
        "pointer reuse after map reset cannot resurrect prior names");

    // The renderer changes: the textures go, what was known of them by hash stays.
    using Hashes = std::vector<uint64_t>;
    index.Clear();
    index.Observe("wall", 1, 21);
    index.Observe("wall", 2, 21);
    index.Observe("wall", 3, 22);
    index.Observe("sign", 1, 21);
    index.Observe("late", 4, 0);
    Check(index.Known("wall").empty() && index.Known("sign").empty(), "nothing is known before a change");
    const auto beforeChange = index.Revision();
    index.ForgetTextures();
    Check(index.Revision() == beforeChange && index.Find(21) == std::vector<std::string>({"sign", "wall"}) &&
          index.Find(22) == std::vector<std::string>({"wall"}) && index.HashCount() == 2, "the owners outlive the textures");
    Check(index.VariantCount() == 0 && index.HashFor("wall", 1) == 0 && index.MaterialCount() == 3, "the identities do not");
    Check(index.Known("wall").size() == 2 && index.Known("sign") == Hashes({21}) && index.Known("late").empty() &&
          index.Known("missing").empty(), "each hash is known once");
    // The address of the old wall now holds the sign's picture, and the other way round.
    index.Observe("wall", 1, 22);
    Check(index.Known("wall") == Hashes({21}), "a known picture at another address");
    index.Observe("wall", 5, 22);
    Check(index.Known("wall") == Hashes({21}) && index.VariantCount() == 2, "and once more: a second variant");
    index.Observe("sign", 3, 23);
    Check(index.Known("sign") == Hashes({21}), "a picture it never had");
    Check(index.Revision() != beforeChange, "which is news for whoever caches the owners");
    const auto known = index.Revision();
    index.Observe("sign", 6, 21);
    index.Observe("wall", 7, 21);
    Check(index.Known("wall").empty() && index.Known("sign").empty() && index.Revision() == known,
        "everything is there again, and nothing changed");
    index.ForgetTextures();
    index.RemoveMaterial("wall");
    Check(index.Find(22).empty() && index.Find(21) == std::vector<std::string>({"sign"}) && index.Known("wall").empty(),
        "invalidation takes what is only known as well");
    index.Clear();
    Check(index.Find(21).empty() && index.Known("sign").empty() && index.HashCount() == 0, "and so does a map reset");

    // Differential oracle scans a separate material->variant model. This covers
    // shared pointers, animation overlap, in-place hash changes and cache resets
    // against the old lookup semantics, without using the index's implementation.
    std::map<std::pair<std::string, uintptr_t>, uint64_t> observed;
    std::set<std::pair<std::string, uint64_t>> kept;  // from before a change of the renderer
    index.Clear();
    std::mt19937 random(0xA57A);
    for (int step = 0; step < 6000; ++step) {
        const std::string name = "material_" + std::to_string(random() % 12);
        const uintptr_t texture = 1 + random() % 8;
        const uint64_t hash = random() % 31;
        const auto action = random() % 100;
        if (action == 0) {
            index.Clear(); observed.clear(); kept.clear();
        } else if (action < 14) {
            index.RemoveMaterial(name);
            for (auto it = observed.begin(); it != observed.end();) {
                if (it->first.first == name) it = observed.erase(it); else ++it;
            }
            for (auto it = kept.begin(); it != kept.end();) {
                if (it->first == name) it = kept.erase(it); else ++it;
            }
        } else if (action < 18) {
            const auto revision = index.Revision();
            index.ForgetTextures();
            for (const auto& item : observed) if (item.second) kept.insert({item.first.first, item.second});
            observed.clear();
            Check(index.Revision() == revision && index.VariantCount() == 0, "a change of the renderer changes no owner");
        } else {
            auto& previous = observed[{name, texture}];
            index.Observe(name, texture, hash);
            if (previous != hash) kept.erase({name, hash});
            previous = hash;
        }
        std::set<uint64_t> left;
        for (const auto& item : kept) if (item.first == name) left.insert(item.second);
        const auto listed = index.Known(name);
        Check(listed.size() == left.size() && std::set<uint64_t>(listed.begin(), listed.end()) == left,
            "what no texture has shown again yet");
        for (uint64_t query = 1; query < 31; ++query) {
            std::set<std::string> expected;
            for (const auto& item : observed)
                if (item.second == query) expected.insert(item.first.first);
            for (const auto& item : kept)
                if (item.second == query) expected.insert(item.first);
            const auto actual = index.Find(query);
            Check(actual == std::vector<std::string>(expected.begin(), expected.end()),
                "indexed lookup matches full-scan oracle after mutation");
        }
        Check(index.Find(0).empty(), "zero never enters reverse index");
    }
    std::cout << "PASS: ownership invariants and 180000 differential lookups\n";
}
