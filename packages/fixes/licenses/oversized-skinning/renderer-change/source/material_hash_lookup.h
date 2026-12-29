#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

// CPU-only ownership index. The caller provides synchronization and owns all
// texture lifetimes; identities are never dereferenced here. Refcounts preserve
// an owner when several animation/stage variants resolve to the same hash.
class MaterialHashLookup {
public:
    void Observe(const std::string& name, uintptr_t texture, uint64_t hash) {
        auto& previous = m_variants[name][texture];
        if (previous == hash) return;
        if (previous) RemoveOwner(previous, name);
        previous = hash;
        if (!hash) return;
        if (++m_owners[hash][name] == 1) ++m_revision;
        SeenAgain(name, hash);
    }

    uint64_t HashFor(const std::string& name, uintptr_t texture) const {
        auto material = m_variants.find(name);
        if (material == m_variants.end()) return 0;
        auto variant = material->second.find(texture);
        return variant == material->second.end() ? 0 : variant->second;
    }

    void RemoveMaterial(const std::string& name) {
        auto material = m_variants.find(name);
        if (material == m_variants.end()) return;
        for (const auto& variant : material->second)
            if (variant.second) RemoveOwner(variant.second, name);
        m_variants.erase(material);
        for (const auto hash : Known(name)) RemoveOwner(hash, name);
        m_known.erase(name);
    }

    // The renderer changes and Source makes its textures again: the identities end here, for an address can come back
    // with another texture. The hashes a material was seen with stay, each once, until a texture shows them again.
    void ForgetTextures() {
        for (auto& material : m_variants) {
            for (const auto& variant : material.second) {
                const auto hash = variant.second;
                if (!hash) continue;
                auto& known = m_known[material.first];
                if (std::find(known.begin(), known.end(), hash) == known.end()) {
                    known.push_back(hash);
                    ++m_owners[hash][material.first];
                }
                RemoveOwner(hash, material.first);
            }
            material.second.clear();
        }
    }

    // The hashes of a material that no texture has shown again yet.
    std::vector<uint64_t> Known(const std::string& name) const {
        if (m_known.empty()) return {};
        const auto material = m_known.find(name);
        return material == m_known.end() ? std::vector<uint64_t>() : material->second;
    }

    void Clear() {
        m_variants.clear();
        m_known.clear();
        m_owners.clear();
        ++m_revision; // Map/cache resets also invalidate callers holding an empty view.
    }

    std::vector<std::string> Find(uint64_t hash) const {
        std::vector<std::string> names;
        auto owners = m_owners.find(hash);
        if (owners != m_owners.end()) {
            for (const auto& owner : owners->second) names.push_back(owner.first);
            std::sort(names.begin(), names.end());
        }
        return names;
    }

    uint64_t Revision() const { return m_revision; }
    size_t MaterialCount() const { return m_variants.size(); }
    size_t HashCount() const { return m_owners.size(); }
    size_t VariantCount() const {
        size_t result = 0;
        for (const auto& material : m_variants) result += material.second.size();
        return result;
    }

private:
    // What was only known (ForgetTextures) has a texture again, with a share of its own.
    void SeenAgain(const std::string& name, uint64_t hash) {
        const auto material = m_known.find(name);
        if (material == m_known.end()) return;
        auto& hashes = material->second;
        const auto known = std::find(hashes.begin(), hashes.end(), hash);
        if (known == hashes.end()) return;
        hashes.erase(known);
        if (hashes.empty()) m_known.erase(material);
        RemoveOwner(hash, name);
    }

    void RemoveOwner(uint64_t hash, const std::string& name) {
        auto owners = m_owners.find(hash);
        auto owner = owners->second.find(name);
        if (--owner->second == 0) {
            owners->second.erase(owner);
            ++m_revision;
        }
        if (owners->second.empty()) m_owners.erase(owners);
    }

    uint64_t m_revision = 1;
    std::unordered_map<std::string, std::unordered_map<uintptr_t, uint64_t>> m_variants;
    std::unordered_map<std::string, std::vector<uint64_t>> m_known;  // empty as long as the renderer does not change
    std::unordered_map<uint64_t, std::unordered_map<std::string, size_t>> m_owners;
};
