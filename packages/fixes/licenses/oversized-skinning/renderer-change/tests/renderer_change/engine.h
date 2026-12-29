// The engine as the texture tracker, the material pipeline and its categoriser see it, for tests that run their own
// sources without the game. Only what those three call is here; renderer_change_test.cpp plays the engine.
// tools/tests/test_renderer_change.py makes the SDK's header names (materialsystem/imaterial.h, ...) lead here.
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d9.h>

#include <cstdarg>
#include <cstdint>
#include <string>
#include <vector>

// The game's file system, and nothing else, is found by its module's name.
HMODULE TestModule(const char* name);
FARPROC TestExport(HMODULE module, const char* name);
#undef GetModuleHandle
#define GetModuleHandle TestModule
#define GetModuleHandleA TestModule
#define GetProcAddress TestExport

#define TEXTURE_GROUP_VGUI "VGUI textures"
#define TEXTURE_GROUP_OTHER "Other textures"

enum MaterialVarFlags_t {
    MATERIAL_VAR_NO_DEBUG_OVERRIDE = 1 << 1,
    MATERIAL_VAR_VERTEXCOLOR = 1 << 4,
    MATERIAL_VAR_VERTEXALPHA = 1 << 5,
    MATERIAL_VAR_ADDITIVE = 1 << 7,
    MATERIAL_VAR_TRANSLUCENT = 1 << 21,
    MATERIAL_VAR_DECAL = 1 << 6,
};

class ITexture {
public:
    virtual const char* GetName() const = 0;
    virtual bool IsError() const = 0;
    virtual int GetActualWidth() const = 0;
    virtual int GetActualHeight() const = 0;
    virtual void IncrementReferenceCount() = 0;
    virtual void DecrementReferenceCount() = 0;
};

class IMaterialVar {
public:
    virtual ITexture* GetTextureValue() = 0;
    virtual const char* GetName() const = 0;
    virtual unsigned short GetNameAsSymbol() const = 0;
    virtual const char* GetStringValue() const = 0;
    virtual int GetIntValue() const = 0;
    virtual const float* GetVecValue() const = 0;
};

class IMaterial {
public:
    virtual const char* GetName() const = 0;
    virtual const char* GetTextureGroupName() const = 0;
    virtual bool InMaterialPage() = 0;
    virtual IMaterial* GetMaterialPage() = 0;
    virtual IMaterialVar* FindVar(const char* name, bool* found, bool complain = true) = 0;
    virtual void IncrementReferenceCount() = 0;
    virtual void DecrementReferenceCount() = 0;
    virtual int ShaderParamCount() const = 0;
    virtual IMaterialVar** GetShaderParams() = 0;
    virtual bool IsErrorMaterial() const = 0;
    virtual const char* GetShaderName() const = 0;
    virtual bool IsPrecached() const = 0;
    virtual bool GetMaterialVarFlag(MaterialVarFlags_t flag) const = 0;
};

class IMatRenderContext {
public:
    virtual void Slot0() {}
    virtual void Slot1() {}
    virtual void Slot2() {}
    virtual void Slot3() {}
    virtual void Slot4() {}
    virtual void Slot5() {}
    virtual void Slot6() {}
    virtual void Bind(IMaterial* material, void* proxy) = 0;  // the slot the tracker takes over
    virtual IMaterial* GetCurrentMaterial() = 0;
};

class IShader {
public:
    virtual const char* GetName() const = 0;
    virtual int GetNumParams() const = 0;
    virtual const char* GetParamName(int parameter) const = 0;
};

class IMaterialSystem {
public:
    virtual int GetShaders(int first, int most, IShader** list) const = 0;
    virtual IMatRenderContext* GetRenderContext() = 0;
    virtual IMaterial* FindMaterial(const char* name, const char* group, bool complain) = 0;
    virtual bool IsMaterialLoaded(const char* name) = 0;
};

// The console, as far as bind_console_controls.h goes. The test registers nothing.
constexpr int FCVAR_NONE = 0, FCVAR_ARCHIVE = 0x80;
class CCommand {};
class ConCommandBase {
public:
    virtual ~ConCommandBase() = default;
    const char* GetName() const { return ""; }
    bool IsFlagSet(int) const { return false; }
    void RemoveFlags(int) {}
};
class IConVar {
public:
    virtual const char* GetName() const = 0;
};
class ConVar : public ConCommandBase {
public:
    bool GetBool() const { return false; }
};
class ConCommand : public ConCommandBase {
public:
    ConCommand(const char*, void (*)(const CCommand&), const char*) {}
};
class ICvar {
public:
    using Changed = void (*)(IConVar*, const char*, float);
    void InstallGlobalChangeCallback(Changed) {}
    void RemoveGlobalChangeCallback(Changed) {}
    ConVar* FindVar(const char*) { return nullptr; }
    ConCommandBase* FindCommandBase(const char*) { return nullptr; }
    ConCommand* FindCommand(const char*) { return nullptr; }
    void RegisterConCommand(ConCommandBase*) {}
    void UnregisterConCommand(ConCommandBase*) {}
};
namespace GarrysMod { namespace Lua {
class ILuaConVars {
public:
    ConVar* CreateConVar(const char*, const char*, const char*, int) { return nullptr; }
};
}}
#define GMOD_LUACONVARS_INTERFACE "LUACONVARS001"
namespace SourceSDK {
class FactoryLoader {
public:
    explicit FactoryLoader(const char*) {}
    template<class T> T* GetInterface(const char*) { return nullptr; }
};
}

using FileHandle_t = void*;
class IFileSystem {
public:
    virtual FileHandle_t Open(const char* name, const char* options, const char* path) = 0;
    virtual int Size(FileHandle_t file) = 0;
    virtual int Read(void* to, int size, FileHandle_t file) = 0;
    virtual void Close(FileHandle_t file) = 0;
};

void Msg(const char* format, ...);
void Warning(const char* format, ...);

namespace remix {
template<class T> class Result {
public:
    Result(T answer) : held(answer), good(true) {}
    explicit operator bool() const { return good; }
    T value() const { return held; }

private:
    T held;
    bool good;
};
class Interface {
public:
    Result<std::uint64_t> dxvk_GetTextureHash(IDirect3DTexture9* texture);
    void AddTextureHash(const char* list, const char* hash);
    void RemoveTextureHash(const char* list, const char* hash);
};
}
