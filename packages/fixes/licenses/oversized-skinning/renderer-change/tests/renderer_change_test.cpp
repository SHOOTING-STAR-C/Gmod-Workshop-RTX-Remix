// A change of the renderer, played against the module's own texture tracker, material pipeline (its worker thread
// included) and categoriser. Their sources are compiled as they are; the engine and the renderer are made up here
// (renderer_change/engine.h). The engine guard's part is Change(): hold, run the queued draws, reload, let go.
//
//   renderer_change_test <scene> [--render] [--seed n]
//
//   values   what nl_rtx_fixes_material_hold_v1 answers, before the module starts, while it runs and after its end
//   changes  24 changes with every texture made anew, at the old addresses in another order
//   kept     24 changes over which the engine keeps its textures
//   mixed    24 changes with some of the textures made anew
//   late     a change while the renderer has not said a hash yet, so that every list of waiting textures is in use
//   race     changes under a worker with work to do; --without-hold leaves the hold out and has to fail
//   wait     the hold waits for the material in hand, and the next one waits for its end
//   limit    a material in hand that is never finished
//   unload   a hold that nobody ends, and the module's end
//   storm    everything at once: draws on the render thread, changes, map resets, single materials forgotten
//
// --render draws on a thread of its own, as the material system's queued rendering does.
#define _CRT_SECURE_NO_WARNINGS
#include "renderer_change/engine.h"

#include "d3d9_texture_tracker.h"
#include "render_thread_vars.h"
#include "renderer_change/module.h"
#include "material_pipeline/material_pipeline.h"
#include "material_pipeline/auto_categorisation/auto_categorisation.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

extern "C" int nl_rtx_fixes_material_hold_v1(int hold);

IMaterialSystem* materials = nullptr;
remix::Interface* g_remix = nullptr;
IDirect3DDevice9Ex* g_d3dDevice = nullptr;

namespace {
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

[[noreturn]] void Fail(const std::string& what) {
    std::printf("FAIL %s\n", what.c_str());
    std::fflush(stdout);
    std::_Exit(1);
}
void Check(bool good, const std::string& what) { if (!good) Fail(what); }
// What another thread still has to do may take its time.
void Eventually(const std::function<bool()>& good, const std::string& what) {
    for (const auto end = Clock::now() + 20s; !good(); std::this_thread::sleep_for(200us))
        if (Clock::now() > end) Fail(what);
}

struct Random {
    std::uint64_t state;
    int Below(int limit) {
        state = state * 6364136223846793005ull + 1442695040888963407ull;
        return static_cast<int>((state >> 33) % static_cast<std::uint32_t>(limit));
    }
    bool Chance(int percent) { return Below(100) < percent; }
    template<class T> void Shuffle(std::vector<T>& list) {
        for (std::size_t i = list.size(); i > 1; --i) std::swap(list[i - 1], list[static_cast<std::size_t>(Below(static_cast<int>(i)))]);
    }
};
Random g_random{1};

// ---- the engine: one lock around every question, except that its reload takes none

std::recursive_mutex g_engine;
std::thread::id g_main;
std::atomic<bool> g_reloading{false};
std::atomic<int> g_askedInReload{0};   // questions to a material from another thread during the reload: the crash
std::atomic<int> g_setUpElsewhere{0};  // materials set up on a thread that is neither the main nor the render thread
std::atomic<int> g_readInDraws{0};     // files read while a frame is drawn
thread_local bool t_renders = false, t_draws = false;

std::unique_lock<std::recursive_mutex> Ask() {
    if (g_reloading.load() && std::this_thread::get_id() != g_main) ++g_askedInReload;
    return std::unique_lock<std::recursive_mutex>(g_engine);
}

std::atomic<int> g_d3dAlive{0};
struct D3DTexture final : IDirect3DTexture9 {
    int width, height;
    std::uint64_t contents;
    std::atomic<int> references{1};
    std::atomic<int> late;  // how often the renderer still answers 0
    D3DTexture(int w, int h, std::uint64_t picture, int answers) : width(w), height(h), contents(picture), late(answers) { ++g_d3dAlive; }
    // Memory as the engine's pools hand it out: what was freed last comes back first.
    static void* operator new(std::size_t size) {
        std::lock_guard<std::recursive_mutex> lock(g_engine);
        if (free_.empty()) return ::operator new(size);
        void* block = free_.back();
        free_.pop_back();
        return block;
    }
    static void operator delete(void* block) {
        std::lock_guard<std::recursive_mutex> lock(g_engine);
        free_.push_back(block);
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return E_NOTIMPL; }
    ULONG STDMETHODCALLTYPE AddRef() override {
        if (references.fetch_add(1) <= 0) Fail("a texture that is gone was taken");
        return 1;
    }
    ULONG STDMETHODCALLTYPE Release() override {
        const int left = references.fetch_sub(1) - 1;
        if (left < 0) Fail("a texture was released once too often");
        if (left == 0) { --g_d3dAlive; delete this; }
        return static_cast<ULONG>(left);
    }
    HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID, const void*, DWORD, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID, void*, DWORD*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) override { return E_NOTIMPL; }
    DWORD STDMETHODCALLTYPE SetPriority(DWORD) override { return 0; }
    DWORD STDMETHODCALLTYPE GetPriority() override { return 0; }
    void STDMETHODCALLTYPE PreLoad() override {}
    D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override { return D3DRTYPE_TEXTURE; }
    DWORD STDMETHODCALLTYPE SetLOD(DWORD) override { return 0; }
    DWORD STDMETHODCALLTYPE GetLOD() override { return 0; }
    DWORD STDMETHODCALLTYPE GetLevelCount() override { return 1; }
    HRESULT STDMETHODCALLTYPE SetAutoGenFilterType(D3DTEXTUREFILTERTYPE) override { return D3D_OK; }
    D3DTEXTUREFILTERTYPE STDMETHODCALLTYPE GetAutoGenFilterType() override { return D3DTEXF_NONE; }
    void STDMETHODCALLTYPE GenerateMipSubLevels() override {}
    HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT, D3DSURFACE_DESC* description) override {
        *description = {};
        description->Width = static_cast<UINT>(width);
        description->Height = static_cast<UINT>(height);
        return D3D_OK;
    }
    HRESULT STDMETHODCALLTYPE GetSurfaceLevel(UINT, IDirect3DSurface9**) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE LockRect(UINT, D3DLOCKED_RECT*, const RECT*, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE UnlockRect(UINT) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE AddDirtyRect(const RECT*) override { return E_NOTIMPL; }

private:
    static inline std::vector<void*> free_;
};

struct Texture final : ITexture {
    std::string name;
    int width, height;
    bool prompt = false;  // the renderer knows its hash at once
    std::atomic<int> references{0};
    std::vector<D3DTexture*> frames;
    std::vector<std::uint64_t> pictures;
    std::atomic<std::size_t> frame{0};
    Texture(std::string called, int w, int h) : name(std::move(called)), width(w), height(h) {}
    const char* GetName() const override { return name.c_str(); }
    bool IsError() const override { return false; }
    int GetActualWidth() const override { return width; }
    int GetActualHeight() const override { return height; }
    void IncrementReferenceCount() override { ++references; }
    void DecrementReferenceCount() override { if (--references < 0) Fail("an engine texture was let go once too often"); }
    void Make(int late) { if (prompt) late = 0; for (const auto picture : pictures) frames.push_back(new D3DTexture(width, height, picture, late)); }
    void Drop() {
        for (auto* one : frames) one->Release();
        frames.clear();
    }
};
Texture* g_errorTexture = nullptr;

const std::vector<std::string> g_parameters = {"$flags", "$basetexture", "$basetexture2", "$envmap", "$detail", "$bumpmap",
                                               "$vertexcolor", "$selfillum", "$emissive"};
struct Variable final : IMaterialVar {
    unsigned short symbol;
    Texture* texture;
    float vector[4] = {};
    Variable(unsigned short name, Texture* value) : symbol(name), texture(value) {}
    ITexture* GetTextureValue() override { const auto lock = Ask(); return texture ? texture : g_errorTexture; }
    const char* GetName() const override { return g_parameters[symbol].c_str(); }
    unsigned short GetNameAsSymbol() const override { return symbol; }
    const char* GetStringValue() const override { const auto lock = Ask(); return texture ? texture->GetName() : ""; }
    int GetIntValue() const override { return 0; }
    const float* GetVecValue() const override { return vector; }
};

struct Shader final : IShader {
    std::string name;
    explicit Shader(const char* called) : name(called) {}
    const char* GetName() const override { return name.c_str(); }
    int GetNumParams() const override { return static_cast<int>(g_parameters.size()); }
    const char* GetParamName(int parameter) const override { return g_parameters[static_cast<std::size_t>(parameter)].c_str(); }
};
std::deque<Shader> g_shaders;
Shader* ShaderOf(const char* name) {
    for (auto& shader : g_shaders) if (shader.name == name) return &shader;
    g_shaders.emplace_back(name);
    return &g_shaders.back();
}

std::function<void()> g_atShaderName;  // Lua, called while the engine sets a material up

struct Material final : IMaterial {
    std::string name;
    Shader* shader;
    Material* page = nullptr;  // for a part of a material page
    Texture *base = nullptr, *base2 = nullptr, *detail = nullptr;
    int flags = 0;
    std::atomic<int> references{0};
    std::atomic<bool> precached{false};
    std::vector<IMaterialVar*> list;
    Material(std::string called, const char* shaderName) : name(std::move(called)), shader(ShaderOf(shaderName)) {}
    ~Material() { Uncache(); }

    void Precache() {
        std::lock_guard<std::recursive_mutex> lock(g_engine);
        if (precached) return;
        for (unsigned short i = 0; i < g_parameters.size(); ++i)
            list.push_back(new Variable(i, i == 1 ? base : i == 2 ? base2 : i == 4 ? detail : nullptr));
        precached = true;
    }
    void Uncache() {
        std::lock_guard<std::recursive_mutex> lock(g_engine);
        precached = false;
        for (auto* variable : list) delete static_cast<Variable*>(variable);
        list.clear();
    }
    void SetUp() {
        if (precached) return;
        if (std::this_thread::get_id() != g_main && !t_renders) ++g_setUpElsewhere;
        Precache();
    }
    const char* GetName() const override { return name.c_str(); }
    const char* GetTextureGroupName() const override { return "Model textures"; }
    bool InMaterialPage() override { return page != nullptr; }
    IMaterial* GetMaterialPage() override { return page; }
    IMaterialVar* FindVar(const char* wanted, bool* found, bool) override {
        const auto lock = Ask();
        SetUp();
        for (auto* variable : list) if (std::strcmp(variable->GetName(), wanted) == 0) { if (found) *found = true; return variable; }
        if (found) *found = false;
        return list[0];
    }
    void IncrementReferenceCount() override { ++references; }
    void DecrementReferenceCount() override { if (--references < 0) Fail("a material was let go once too often"); }
    int ShaderParamCount() const override { const auto lock = Ask(); return static_cast<int>(list.size()); }
    IMaterialVar** GetShaderParams() override { const auto lock = Ask(); return list.empty() ? nullptr : list.data(); }
    bool IsErrorMaterial() const override { return false; }
    // The one question here that sets a material up. A part of a page passes it on to the page.
    const char* GetShaderName() const override {
        if (page) return page->GetShaderName();
        if (g_atShaderName && std::this_thread::get_id() == g_main) g_atShaderName();
        const auto lock = Ask();
        const_cast<Material*>(this)->SetUp();
        return shader->name.c_str();
    }
    bool IsPrecached() const override { const auto lock = Ask(); return precached; }
    bool GetMaterialVarFlag(MaterialVarFlags_t flag) const override { const auto lock = Ask(); return precached && (flags & flag) != 0; }
};

struct Context final : IMatRenderContext {
    Material* current = nullptr;
    void Bind(IMaterial* material, void*) override {
        current = static_cast<Material*>(material);
        if (current) current->Precache();
    }
    IMaterial* GetCurrentMaterial() override { return current; }
} g_context;

struct Files final : IFileSystem {
    std::map<std::string, std::string> text;
    struct Open_ { const std::string* text; };
    FileHandle_t Open(const char* name, const char*, const char*) override {
        std::lock_guard<std::recursive_mutex> lock(g_engine);
        g_readInDraws += t_draws;
        const auto at = text.find(name);
        return at == text.end() ? nullptr : new Open_{&at->second};
    }
    int Size(FileHandle_t file) override { return static_cast<int>(static_cast<Open_*>(file)->text->size()); }
    int Read(void* to, int size, FileHandle_t file) override {
        std::memcpy(to, static_cast<Open_*>(file)->text->data(), static_cast<std::size_t>(size));
        return size;
    }
    void Close(FileHandle_t file) override { delete static_cast<Open_*>(file); }
} g_files;

struct System final : IMaterialSystem {
    std::map<std::string, Material*> all;
    IMatRenderContext* GetRenderContext() override { return &g_context; }
    int GetShaders(int first, int most, IShader** list) const override {
        int found = 0;
        for (auto& shader : g_shaders) if (first-- <= 0 && found < most) list[found++] = &shader;
        return found;
    }
    IMaterial* FindMaterial(const char* name, const char*, bool) override {
        const auto lock = Ask();
        const auto at = all.find(name);
        return at == all.end() ? nullptr : at->second;
    }
    bool IsMaterialLoaded(const char* name) override { const auto lock = Ask(); return all.count(name) != 0; }
} g_system;

struct Device { void** table; };
void* g_deviceTable[134] = {};
Device g_device{g_deviceTable};
HRESULT STDMETHODCALLTYPE DeviceSetTexture(IDirect3DDevice9*, DWORD, IDirect3DBaseTexture9*) { return D3D_OK; }

__declspec(noinline) void Bind(IMatRenderContext* context, Material* material) { context->Bind(material, nullptr); }
__declspec(noinline) void Set(DWORD stage, D3DTexture* texture) {
    using Call = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, IDirect3DBaseTexture9*);
    reinterpret_cast<Call>(g_deviceTable[65])(reinterpret_cast<IDirect3DDevice9*>(&g_device), stage, texture);
}

// ---- the renderer's API, and the parts of the module that are stand-ins

std::mutex g_listLock;
std::map<std::string, std::set<std::string>> g_lists;

// The worker's work on one material: from its first stage to its last. The gate keeps it in the first one.
std::atomic<int> g_started{0}, g_finished{0};
std::mutex g_gateLock;
std::condition_variable g_gateMoved;
bool g_gateShut = false;
std::atomic<int> g_workFor{0};  // microseconds a material takes
void Gate(bool shut) {
    { std::lock_guard<std::mutex> lock(g_gateLock); g_gateShut = shut; }
    g_gateMoved.notify_all();
}

} // namespace

HMODULE TestModule(const char* name) { return std::strcmp(name, "filesystem_stdio.dll") ? nullptr : reinterpret_cast<HMODULE>(&g_files); }
static void* TestInterface(const char*, int*) { return &g_files; }
FARPROC TestExport(HMODULE, const char*) { return reinterpret_cast<FARPROC>(&TestInterface); }
void Msg(const char*, ...) {}
void Warning(const char* format, ...) {
    if (!std::strstr(format, "exception")) return;
    std::printf("the module warns: %s", format);
}

remix::Result<std::uint64_t> remix::Interface::dxvk_GetTextureHash(IDirect3DTexture9* texture) {
    auto* real = static_cast<D3DTexture*>(texture);
    if (real->references.load() <= 0) Fail("the renderer was asked about a texture that is gone");
    if (real->late.load() > 0) { --real->late; return std::uint64_t{0}; }
    return real->contents;
}
void remix::Interface::AddTextureHash(const char* list, const char* hash) {
    std::lock_guard<std::mutex> lock(g_listLock);
    g_lists[list].insert(hash);
}
void remix::Interface::RemoveTextureHash(const char* list, const char* hash) {
    std::lock_guard<std::mutex> lock(g_listLock);
    g_lists[list].erase(hash);
}
bool AddForceAlbedoHashCpp(std::uint64_t) { return true; }
bool RemoveForceAlbedoHashCpp(std::uint64_t) { return true; }
void ClearForceAlbedoHashesCpp() {}

bool MaterialPipeline::ShaderFixes::NeedsFix(const std::string&, IMaterial* material) {
    ++g_started;
    {
        std::unique_lock<std::mutex> lock(g_gateLock);
        g_gateMoved.wait(lock, [] { return !g_gateShut; });
    }
    if (const int us = g_workFor.load()) std::this_thread::sleep_for(std::chrono::microseconds(us));
    return material && !material->GetShaderName();
}
int MaterialPipeline::ToPBR::TextureProcessor::QueueMaterialsForProcessing() { ++g_finished; return 0; }

namespace {
using MaterialPipeline::Pipeline;
namespace AutoCategorisation = MaterialPipeline::AutoCategorisation;

D3D9TextureTracker& Tracker() { return D3D9TextureTracker::Instance(); }

// Draws on the thread that renders. Without --render that is the main thread, and a posted frame is drawn at Finish.
class Renderer {
public:
    explicit Renderer(bool own) {
        if (!own) return;
        thread_ = std::thread([this] {
            t_renders = true;
            for (std::unique_lock<std::mutex> lock(lock_);;) {
                moved_.wait(lock, [this] { return end_ || !frames_.empty(); });
                if (frames_.empty()) return;
                auto frame = std::move(frames_.front());
                lock.unlock();
                Draw(frame);
                lock.lock();
                frames_.pop_front();
                moved_.notify_all();
            }
        });
    }
    ~Renderer() {
        if (!thread_.joinable()) return;
        { std::lock_guard<std::mutex> lock(lock_); end_ = true; }
        moved_.notify_all();
        thread_.join();
    }
    void Post(std::function<void()> frame) {
        { std::lock_guard<std::mutex> lock(lock_); frames_.push_back(std::move(frame)); }
        moved_.notify_all();
    }
    void Finish() {
        if (!thread_.joinable()) {
            for (; !frames_.empty(); frames_.pop_front()) Draw(frames_.front());
            return;
        }
        std::unique_lock<std::mutex> lock(lock_);
        moved_.wait(lock, [this] { return frames_.empty(); });
    }

private:
    static void Draw(const std::function<void()>& frame) {
        t_draws = true;
        frame();
        t_draws = false;
    }
    std::thread thread_;
    std::mutex lock_;
    std::condition_variable moved_;
    std::deque<std::function<void()>> frames_;
    bool end_ = false;
};

// What the module knows by name and by hash. A change of the renderer must leave it as it was.
struct Knowledge {
    std::map<std::string, std::set<std::uint64_t>> hashes;      // of each material the tracker has
    std::map<std::uint64_t, std::vector<std::string>> owners;   // RemixMaterial.FindMaterialByHash
    std::map<std::uint64_t, std::uint32_t> categories;
    std::map<std::string, std::set<std::string>> lists;         // the renderer's texture lists
    std::uint64_t revision = 0;                                 // of the owners: Lua looks again when it moves
    std::string Difference(const Knowledge& other) const {
        const auto count = [](const auto& map) { std::size_t all = 0; for (const auto& entry : map) all += entry.second.size(); return std::to_string(all); };
        if (hashes != other.hashes) return "materials' hashes, " + count(hashes) + " and " + count(other.hashes);
        if (owners != other.owners) return "hashes' owners, " + count(owners) + " and " + count(other.owners);
        if (categories != other.categories) return "categories";
        if (lists != other.lists) return "the renderer's lists, " + count(lists) + " and " + count(other.lists);
        if (revision != other.revision) return "the owners' revision";
        return "";
    }
};

struct World {
    std::vector<std::unique_ptr<Material>> all;
    std::vector<std::unique_ptr<Texture>> textures;
    Texture* lightmap = nullptr;
    Renderer renderer;
    remix::Interface remix;
    std::uint64_t pictures = 0x1000;
    int engineHolds = 0;
    const bool late;  // whether the renderer lets the tracker wait for some of the hashes

    int Late() { return late && g_random.Chance(25) ? 1 + g_random.Below(3) : 0; }

    Texture* NewTexture(const std::string& name, int frames = 1) {
        const int side = 32 << g_random.Below(4);
        textures.push_back(std::make_unique<Texture>(name, side, 32 << g_random.Below(4)));
        auto* made = textures.back().get();
        for (int i = 0; i < frames; ++i) made->pictures.push_back(pictures++);
        made->Make(Late());
        engineHolds += frames;
        return made;
    }
    static void Prompt(Texture* texture, bool always) {
        texture->prompt = always;
        texture->Drop();
        texture->Make(0);
    }
    Material* NewMaterial(const std::string& name, const char* shader, const char* more = "", int frames = 1) {
        all.push_back(std::make_unique<Material>(name, shader));
        auto* made = all.back().get();
        made->base = NewTexture(name + "_color", frames);
        g_files.text["materials/" + name + ".vmt"] =
            std::string("\"") + shader + "\"\n{\n\t\"$basetexture\" \"" + name + "_color\"\n" + more + "}\n";
        g_system.all[name] = made;
        return made;
    }

    World(int size, bool render, bool lateHashes) : renderer(render), late(lateHashes) {
        g_errorTexture = NewTexture("error");
        lightmap = NewTexture("[lightmap0]");
        std::vector<std::string> world;
        for (int i = 0; i < size; ++i) {
            const auto n = std::to_string(i);
            NewMaterial("models/crate" + n, "VertexLitGeneric");
            NewMaterial("models/coat" + n, "VertexLitGeneric")->detail = NewTexture("detail/noise" + n);
            // The tracker keeps a second reference to a world texture whose hash is late, for as long as no category waits
            // too. It looks for the late hash of a second base once a second, when Lua asks. One of each is enough.
            auto* wall = NewMaterial("brick/wall" + n, "LightmappedGeneric")->base;
            auto* grass = NewMaterial("nature/blend" + n, "WorldVertexTransition")->base2 = NewTexture("nature/grass" + n);
            if (i) Prompt(wall, true);
            Prompt(grass, i != 0);
            NewMaterial("decals/mark" + n, "LightmappedGeneric", "\t\"$decal\" \"1\"\n");
            NewMaterial("effects/spark" + n, "UnlitGeneric", "\t\"$vertexcolor\" \"1\"\n")->flags = MATERIAL_VAR_VERTEXCOLOR;
            NewMaterial("nature/lake" + n, "Water", "", 3);
            NewMaterial("vgui/icon" + n, "UnlitGeneric");
            world.push_back("brick/wall" + n);
            // Two materials with one picture: a hash with two owners.
            auto* twin = NewMaterial("models/twin" + n, "VertexLitGeneric");
            engineHolds -= 1;
            twin->base->Drop();
            twin->base->pictures = all[static_cast<std::size_t>(g_random.Below(static_cast<int>(all.size() - 1)))]->base->pictures;
            engineHolds += static_cast<int>(twin->base->pictures.size());
            twin->base->Make(0);
        }
        materials = &g_system;
        g_remix = &remix;
        g_d3dDevice = reinterpret_cast<IDirect3DDevice9Ex*>(&g_device);
        g_deviceTable[65] = reinterpret_cast<void*>(&DeviceSetTexture);
        Start();
        Pipeline::Instance().SetWorldTextures(world);
        for (const auto& name : world) Tracker().RegisterBSPWorldMaterial(name);
    }
    void Start() { Check(Pipeline::Initialize(&remix, nullptr), "the pipeline did not start"); }

    void Draw(Material* material) {
        Bind(&g_context, material);
        auto* base = material->base;
        Set(0, base->frames[base->frame]);
        base->frame = (base->frame + 1) % base->frames.size();
        if (material->base2) Set(1, material->base2->frames[0]);
        else if (material->detail) Set(1, material->detail->frames[0]);
        else Set(1, lightmap->frames[0]);
    }
    // One frame, on the thread that renders. `part`: how many of a hundred materials are in view.
    void Frame(int part = 100, int times = 4) {
        std::vector<Material*> view;
        for (auto& material : all) if (g_random.Chance(part)) view.push_back(material.get());
        g_random.Shuffle(view);
        renderer.Post([this, view, times] { for (int again = 0; again < times; ++again) for (auto* material : view) Draw(material); });
    }
    void Think() { Pipeline::Instance().ProcessPendingMaterials(); }  // the fixes' own hook of that name
    // Until nothing waits any more: no hash, no category, no material on its way to the worker or in its hand.
    void Settle() {
        renderer.Finish();
        Eventually([this] {
            renderer.Post([this] { for (int i = 0; i < 100; ++i) Set(5, nullptr); });  // the hook retries every hundredth call
            renderer.Finish();
            Think();
            return Tracker().GetPendingHashResolutionCount() == 0 && Tracker().GetPendingCount() == 0 &&
                   AutoCategorisation::GetPendingCount() == 0 && Pipeline::Instance().GetQueueSize() == 0 && g_started == g_finished;
        }, "the module does not come to rest");
    }

    // The engine's ReloadMaterials: every material taken apart and set up again, without a lock.
    void Reload(int anew, bool hold, int answers) {
        g_reloading = true;
        for (auto& material : all) material->Uncache();
        std::this_thread::sleep_for(5ms);
        std::vector<Texture*> made;
        for (auto& texture : textures) if (g_random.Chance(anew)) made.push_back(texture.get());
        for (auto* texture : made) texture->Drop();
        if (hold && anew == 100) Check(g_d3dAlive == 0, "textures from before the change are still held: " + std::to_string(g_d3dAlive));
        g_random.Shuffle(made);
        for (auto* texture : made) { texture->Make(answers ? answers : Late()); texture->frame = 0; }
        std::this_thread::sleep_for(5ms);
        for (auto& material : all) material->Precache();
        g_reloading = false;
        if (hold) Check(g_d3dAlive == engineHolds, "textures are alive that the engine does not have");
    }
    // What the engine guard does. A frame may still be on its way when it asks for the hold.
    void Change(int anew, bool hold = true, int answers = 0) {
        if (hold) Check(nl_rtx_fixes_material_hold_v1(1) == 1, "no hold");
        renderer.Finish();
        if (hold) Check(ModuleHolds() == 0, "textures were taken after the hold");
        Reload(anew, hold, answers);
        if (hold) Check(nl_rtx_fixes_material_hold_v1(0) == 0, "the hold does not end");
    }

    int ModuleHolds() const {
        int held = 0;
        for (auto& texture : textures) for (auto* one : texture->frames) held += one->references - 1;
        return held;
    }
    Knowledge Know() const {
        Knowledge known;
        for (const auto& name : Tracker().GetCachedMaterials()) {
            auto& hashes = known.hashes[name];
            const auto variants = Tracker().GetTextureVariantsForMaterial(name.c_str());
            for (auto* texture : variants) if (static_cast<D3DTexture*>(texture)->late == 0) hashes.insert(static_cast<D3DTexture*>(texture)->contents);
            for (const auto hash : variants.KnownHashes()) hashes.insert(hash);
        }
        for (std::uint64_t hash = 0x1000; hash < pictures; ++hash) {
            std::vector<std::string> names;
            Check(Tracker().FindMaterialsByHash(hash, names, known.revision), "the owners of a hash are not available");
            if (!names.empty()) known.owners[hash] = names;
            std::uint32_t mine = 0, theirs = 0;
            Tracker().GetHashCategoryFlags(hash, &mine);
            AutoCategorisation::GetHashCategoryFlags(hash, &theirs);
            if (mine | theirs) known.categories[hash] = mine | theirs;
        }
        std::lock_guard<std::mutex> lock(g_listLock);
        known.lists = g_lists;
        return known;
    }
    // Every texture that was drawn is held once for each of its materials (twins have textures of their own), the
    // interface's and the lightmap never, a detail texture not at all.
    int SceneHolds() const {
        int expected = 0;
        for (auto& material : all) if (material->name.compare(0, 5, "vgui/")) {
            expected += static_cast<int>(material->base->frames.size());
            if (material->base2) expected += 1;
        }
        return expected;
    }
    // Whether Remix lays this material's picture on what is under it. A decal has to be known as one for that.
    static bool IsDecal(const Material* material) {
        char hash[32];
        std::snprintf(hash, sizeof(hash), "0x%llX", static_cast<unsigned long long>(material->base->pictures[0]));
        std::lock_guard<std::mutex> lock(g_listLock);
        return g_lists["rtx.decalTextures"].count(hash) != 0;
    }
    static std::size_t Kept(const std::string& name) { return Tracker().GetTextureVariantsForMaterial(name.c_str()).KnownHashes().size(); }
    std::string Wrong() const {
        for (auto& texture : textures) for (auto* one : texture->frames) {
            const bool scene = texture->name.find("_color") != std::string::npos || texture->name.compare(0, 12, "nature/grass") == 0;
            const int held = one->references - 1, wanted = scene && texture->name.compare(0, 5, "vgui/") ? 1 : 0;
            if (held != wanted && !(late && held == 2 && texture->name == "brick/wall0_color"))
                return texture->name + " is held " + std::to_string(held) + " times, not " + std::to_string(wanted);
        }
        for (const auto& name : Tracker().GetCachedMaterials())
            if ((!late || name != "nature/blend0_stage1") && Kept(name)) return "a hash of " + name + " is kept beside its texture";
        return Tracker().GetMaterialHashStats().variants == static_cast<std::size_t>(SceneHolds()) ? "" : "the owners' index knows other textures";
    }
    // Draws everything and lets it come to rest: then each texture is held once, and what was kept for the materials is
    // with their textures.
    void DrawAll(const std::string& when) {
        Frame();
        Settle();
        std::string wrong;
        for (const auto end = Clock::now() + 20s; !(wrong = Wrong()).empty(); std::this_thread::sleep_for(200us))
            if (Clock::now() > end) Fail(when + ": " + wrong);
    }
    void Stop() {
        renderer.Finish();
        Pipeline::Shutdown();
        Check(ModuleHolds() == 0, "textures are held after the module's end");
        for (auto& material : all) Check(material->references == 0, "a material is held after the module's end");
        for (auto& texture : textures) Check(texture->references == 0, "an engine texture is held after the module's end");
    }
    ~World() {
        for (auto& texture : textures) texture->Drop();
        Check(g_d3dAlive == 0, "a texture outlived everything");
    }
};

void Same(const Knowledge& before, const Knowledge& now, const std::string& when) {
    const auto difference = before.Difference(now);
    if (!difference.empty()) Fail(when + ": not the same: " + difference);
}

void Changes(bool render, int anew) {
    World world(12, render, true);
    world.DrawAll("before the first change");
    const auto before = world.Know();
    // The interface's materials are not tracked; the blends' second bases have a name of their own.
    Check(before.hashes.size() == world.all.size() && !before.categories.empty() && before.lists.size() >= 3,
        "the world is too poor to show a loss");
    int decals = 0;
    for (const auto& material : world.all) if (material->name.compare(0, 7, "decals/") == 0) decals += World::IsDecal(material.get());
    Check(decals > 0, "no decal is known as one");  // some share their picture with a model, and are none for that
    for (int change = 1; change <= 24; ++change) {
        const std::string when = "change " + std::to_string(change);
        world.Frame(60);  // still queued, or being drawn, when the change begins
        world.Change(anew, true, change % 2);  // every other time as Remix does it: it knows a picture once it was drawn
        Same(before, world.Know(), when + ", nothing drawn yet");
        for (const auto& known : before.hashes)
            Check(known.second.count(Pipeline::Instance().GetTextureHash(known.first)) != 0, when + ": MaterialPipeline.GetTextureHash has lost " + known.first);
        g_readInDraws = 0;
        if (change % 3) {
            world.Frame(40);
            world.Think();
        } else {
            world.DrawAll(when);
        }
        world.Settle();
        Same(before, world.Know(), when + ", drawn again");
        Check(!g_readInDraws, when + ": draws read files of materials that the tracker knew, " + std::to_string(g_readInDraws));
    }
    Eventually([] { std::uint64_t revision = 0; Tracker().GetMaterialHashRevision(revision); return !World::Kept("nature/blend0_stage1"); },
        "the late hash of a second base is not found");
    Same(before, world.Know(), "in the end");
    const auto* fresh = world.NewMaterial("decals/late_mark", "LightmappedGeneric", "\t\"$decal\" \"1\"\n");
    world.DrawAll("with a decal that was never drawn before");
    Check(World::IsDecal(fresh), "a decal first drawn after a change is none");
    world.Stop();
}

void Late(bool render) {
    World world(4, render, true);
    world.DrawAll("before the change");
    const auto before = world.Know();
    world.Change(100, true, 1 << 30);
    world.Frame();
    world.renderer.Finish();
    const auto waiting = [] { return std::vector<std::size_t>{Tracker().GetPendingHashResolutionCount(), Tracker().GetPendingCount(), AutoCategorisation::GetPendingCount()}; };
    for (const auto count : waiting()) Check(count > 0, "a list of waiting textures is empty");
    Check(nl_rtx_fixes_material_hold_v1(1) == 1 && world.ModuleHolds() == 0, "waiting textures are held");
    Check(waiting() == std::vector<std::size_t>(3), "a list still waits for textures that were let go");
    Same(before, world.Know(), "with nothing but waiting textures");
    Check(nl_rtx_fixes_material_hold_v1(0) == 0, "the hold does not end");
    world.Change(100);
    world.DrawAll("after the renderer has caught up");
    Same(before, world.Know(), "after the renderer has caught up");
    world.Stop();
}

void Race(bool render, bool hold) {
    World world(12, render, false);
    g_workFor = 100;
    int busy = 0;
    for (int change = 0; change < 12; ++change) {
        world.Frame();
        world.renderer.Finish();
        world.Think();
        busy += Pipeline::Instance().GetQueueSize() > 0;
        world.Change(100, hold);
        if (!hold) world.Settle();
    }
    Check(busy >= 3, "the worker had nothing to do");
    const int finished = g_finished;
    if (hold) world.DrawAll("after the last change");
    Check(!hold || g_finished > finished, "the worker did not go on");
    if (g_askedInReload) Fail("a worker's questions during the reload: " + std::to_string(g_askedInReload));
    Check(g_setUpElsewhere == 0, "the worker set a material up");
    world.Stop();
}

void Wait(bool render) {
    World world(3, render, false);
    Gate(true);
    world.Frame();
    world.renderer.Finish();
    world.Think();
    Eventually([] { return g_started == 1; }, "the worker does not start");
    std::atomic<bool> opened{false};
    std::thread later([&] { std::this_thread::sleep_for(150ms); opened = true; Gate(false); });
    Check(nl_rtx_fixes_material_hold_v1(1) == 1, "no hold");
    Check(opened && g_finished == 1 && g_started == 1, "the hold did not wait for the material in hand, or let the next one in");
    later.join();
    Check(world.ModuleHolds() == 0, "textures are held");
    // One that arrives all the same waits for the end of the hold. The engine has taken it apart since, and the page of
    // another, which is set up itself: nobody but the engine may set them up again.
    auto* crate = world.all[0].get();
    Material page("decals/page", "LightmappedGeneric"), part("decals/page_part", "LightmappedGeneric");
    page.base = crate->base;
    part.page = &page;
    part.Precache();
    g_system.all[part.name] = &part;
    crate->Uncache();
    for (auto* material : {crate, &part})
        Pipeline::OnNewMaterialDetected(material->name, crate->base->pictures[0], crate->base->frames[0]);
    world.Think();
    std::this_thread::sleep_for(100ms);
    Check(g_started == 1 && Pipeline::Instance().GetQueueSize() == 2, "the worker took a material during the hold");
    Check(nl_rtx_fixes_material_hold_v1(0) == 0, "the hold does not end");
    Eventually([] { return g_finished == 3; }, "the worker does not go on");
    Check(g_setUpElsewhere == 0 && !crate->precached && !page.precached, "the worker set a material up");
    world.Stop();
}

void Limit(bool render) {
    World world(3, render, false);
    Gate(true);
    world.Frame();
    world.renderer.Finish();
    world.Think();
    Eventually([] { return g_started == 1; }, "the worker does not start");
    const auto held = world.ModuleHolds();
    const auto start = Clock::now();
    Check(nl_rtx_fixes_material_hold_v1(1) == -1, "a hold over a material that is never finished");
    const auto waited = Clock::now() - start;
    Check(waited > 5s && waited < 40s, "the limit is not what it was");
    Check(held > 0 && world.ModuleHolds() == held, "a hold that failed let textures go");
    Gate(false);
    world.DrawAll("after a hold that failed");
    world.Change(100);
    world.Stop();
}

void Values(bool render) {
    const auto odd = [](const char* when) {
        for (const int value : {2, -1, 100, -2147483647 - 1})
            Check(nl_rtx_fixes_material_hold_v1(value) == -1, std::string("an answer to a value without a meaning, ") + when);
    };
    const auto idle = [&](const char* when) {
        odd(when);
        Check(nl_rtx_fixes_material_hold_v1(1) == 1 && nl_rtx_fixes_material_hold_v1(1) == 1 &&
              nl_rtx_fixes_material_hold_v1(0) == 0 && nl_rtx_fixes_material_hold_v1(0) == 0, std::string("the answers ") + when);
    };
    idle("before the module starts");
    World world(3, render, false);
    world.DrawAll("before the first hold");
    const int all = world.SceneHolds();
    odd("while it runs");
    Check(all > 0 && world.ModuleHolds() == all, "a value without a meaning let textures go");
    Check(nl_rtx_fixes_material_hold_v1(0) == 0 && world.ModuleHolds() == all, "an end without a hold let textures go");

    Check(nl_rtx_fixes_material_hold_v1(1) == 1 && world.ModuleHolds() == 0, "the hold lets the textures go");
    odd("during a hold");
    world.Frame();
    world.renderer.Finish();
    Check(world.ModuleHolds() == 0, "a draw during the hold gave the tracker a texture");
    Check(nl_rtx_fixes_material_hold_v1(1) == 1, "a second hold");
    // Holds are not counted: one end ends them.
    Check(nl_rtx_fixes_material_hold_v1(0) == 0, "the hold does not end");
    world.DrawAll("after the hold");

    // From inside one of the tracker's own walks over its cache: Lua that runs while a material is set up.
    int answer = 0;
    g_atShaderName = [&] { if (!answer) answer = nl_rtx_fixes_material_hold_v1(1); };
    Tracker().RescanAllMaterials();
    g_atShaderName = nullptr;
    Check(answer == -1 && world.ModuleHolds() == all, "a hold took the textures from under a walk");
    const int finished = g_finished;
    auto* crate = world.all[0].get();
    Pipeline::OnNewMaterialDetected(crate->name, crate->base->pictures[0], crate->base->frames[0]);
    world.Think();
    Eventually([&] { return g_finished == finished + 1; }, "a hold that failed kept the worker");
    Tracker().InvalidateMaterialCache(crate->name.c_str());
    world.DrawAll("after a hold that failed");
    world.Stop();
    idle("after the module's end");
}

void Unload(bool render) {
    World world(3, render, false);
    world.DrawAll("before the hold");
    Check(nl_rtx_fixes_material_hold_v1(1) == 1, "no hold");
    auto* crate = world.all[0].get();
    for (int i = 0; i < 5; ++i) Pipeline::OnNewMaterialDetected(crate->name, crate->base->pictures[0], crate->base->frames[0]);
    world.Think();
    const auto start = Clock::now();
    world.Stop();
    Check(Clock::now() - start < 5s, "a hold that nobody ended kept the module from its end");
    // The next client Lua state starts the module anew. Nothing is held in it.
    world.Start();
    const int finished = g_finished;
    world.DrawAll("after a new start");
    Check(g_finished > finished, "the module starts with a hold");
    // A map's end stops the worker and starts it again. A worker on its way to its queue must not miss the call.
    for (int i = 0; i < 300; ++i) Pipeline::Instance().ClearMapState();
    world.Stop();
}

void Storm(bool render) {
    World world(8, render, true);
    g_workFor = 20;
    const auto end = Clock::now() + 3s;
    int changes = 0;
    while (Clock::now() < end || changes < 20) {
        if (g_random.Chance(60)) world.Frame(g_random.Below(100), 1 + g_random.Below(3));
        if (g_random.Chance(50)) world.Think();
        auto* material = world.all[static_cast<std::size_t>(g_random.Below(static_cast<int>(world.all.size())))].get();
        switch (g_random.Below(12)) {
        case 0: case 1: case 2: world.Change(g_random.Chance(50) ? 100 : g_random.Below(100)); ++changes; break;
        case 3: Pipeline::Instance().ClearMapState(); break;
        case 4: case 5: Tracker().InvalidateMaterialCache(material->name.c_str()); break;
        case 6: Tracker().RescanAllMaterials(); break;
        case 7: Tracker().RecheckWorldTextures(); break;
        case 8: world.renderer.Finish(); break;
        case 9: world.renderer.Finish(); (void)world.Know(); break;
        default: break;
        }
    }
    world.Settle();
    Check(g_askedInReload == 0 && g_setUpElsewhere == 0, "the worker met the engine's reload");
    world.Stop();
}

} // namespace

int main(int count, char** arguments) {
    std::string scene;
    bool render = false, hold = true;
    for (int i = 1; i < count; ++i) {
        const std::string argument = arguments[i];
        if (argument == "--render") render = true;
        else if (argument == "--without-hold") hold = false;
        else if (argument == "--seed" && i + 1 < count) g_random.state = std::strtoull(arguments[++i], nullptr, 10) * 7919 + 17;
        else if (scene.empty()) scene = argument;
        else Fail("unknown argument " + argument);
    }
    g_main = std::this_thread::get_id();
    RenderThreadVars::RecordMainThread();
    if (scene == "values") Values(render);
    else if (scene == "changes") Changes(render, 100);
    else if (scene == "kept") Changes(render, 0);
    else if (scene == "mixed") Changes(render, 50);
    else if (scene == "late") Late(render);
    else if (scene == "race") Race(render, hold);
    else if (scene == "wait") Wait(render);
    else if (scene == "limit") Limit(render);
    else if (scene == "unload") Unload(render);
    else if (scene == "storm") Storm(render);
    else Fail("unknown scene " + scene);
    std::printf("PASS %s, drawn on the %s thread\n", scene.c_str(), render ? "render" : "main");
    return 0;
}
