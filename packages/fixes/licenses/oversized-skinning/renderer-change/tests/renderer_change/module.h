// The parts of the module beside the pipeline that these tests do not run: what the pipeline calls of them, and no more.
// tools/tests/test_renderer_change.py makes their header names lead here (to_pbr/to_pbr.h, shader_fixes/shader_fixes.h,
// hash_collision_fixer/hash_collision_fixer.h, remixapi/material_lua_bindings.h).
#pragma once
#include "renderer_change/engine.h"

#include <GarrysMod/Lua/Interface.h>

bool AddForceAlbedoHashCpp(std::uint64_t hash);
bool RemoveForceAlbedoHashCpp(std::uint64_t hash);
void ClearForceAlbedoHashesCpp();

namespace MaterialPipeline {
namespace ShaderFixes {
struct FixResult { bool applied = false; std::string description; };
inline void Initialize() {}
inline void Shutdown() {}
inline void RegisterLuaBindings(GarrysMod::Lua::ILuaBase*) {}
// The worker's first stage. The real one asks the material for its shader's name too.
bool NeedsFix(const std::string& name, IMaterial* material);
inline FixResult ApplyFix(const std::string&, IMaterial*) { return {}; }
}
namespace HashCollisionFixer {
inline void Initialize() {}
inline void Shutdown() {}
inline void RegisterLuaBindings(GarrysMod::Lua::ILuaBase*) {}
inline bool CheckMaterial(IFileSystem*, const std::string&, const std::string&, bool) { return false; }
}
namespace ToPBR {
inline void InitializeToPBRLuaBindings(GarrysMod::Lua::ILuaBase*) {}
class TextureProcessor {
public:
    struct Stats {
        int materialsProcessed = 0, texturesUploaded = 0, materialsWithNormals = 0, materialsWithRoughness = 0, failedConversions = 0;
    };
    static TextureProcessor& Instance() { static TextureProcessor one; return one; }
    bool Initialize(remix::Interface*) { return true; }
    void Shutdown() {}
    int QueueMaterialsForProcessing();  // the worker's last stage
    void OnNewMaterialDetected(const std::string&, std::uint64_t) {}
    void WriteUSDAIfNeeded() {}
    void AppendToUSDAAsync() {}
    void CancelPendingWork() {}
    void ClearCache() {}
    bool ProcessSingleMaterial(const std::string&) { return true; }
    int ProcessTrackedMaterialsBatch(int) { return 0; }
    bool IsMaterialProcessed(const std::string&) const { return false; }
    bool IsProcessingInBackground() const { return false; }
    std::size_t GetQueuedMaterialCount() const { return 0; }
    Stats GetStats() const { return {}; }
    void SetAutoProcessing(bool) {}
    void SetDebugOutput(bool) {}
    void SetMetallicGeneration(bool) {}
    void SetAutoDiscover(bool) {}
    void SetParseCommentedProperties(bool) {}
    void SetOutputDirectory(const std::string&) {}
};
}
}
namespace HashCollisionFixer = MaterialPipeline::HashCollisionFixer;
