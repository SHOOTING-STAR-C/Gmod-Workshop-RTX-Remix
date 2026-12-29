// What the skinning hooks do to a draw of Source's own shaders: nothing. And that path tracing gets what it got.
//
// hooks.inl holds the functions as they stand in source/HardwareSkinningHooks.cpp and source/modelload_fixes.cpp
// (tools/tests/test_renderer_change.py cuts them out). Around them are a device that keeps its state and counts what it is
// asked and told, the engine's account of that state, and as much of studiorender as the functions touch.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d9.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <utility>

#include "../source/eye_texgen_state.h"
#include "../source/oversized_skinning_policy.h"

static void Check(bool good, const char* what) {
    if (good) return;
    std::printf("FAIL %s\n", what);
    std::exit(1);
}

struct FakeShader {
    int references = 1;
    ULONG AddRef() { return static_cast<ULONG>(++references); }
    ULONG Release() { return static_cast<ULONG>(--references); }
};
struct FakeDeclaration {
    D3DVERTEXELEMENT9 elements[4];
    int references = 1;
    ULONG AddRef() { return static_cast<ULONG>(++references); }
    ULONG Release() { return static_cast<ULONG>(--references); }
    HRESULT GetDeclaration(D3DVERTEXELEMENT9* to, UINT* count) { std::memcpy(to, elements, sizeof(elements)); *count = 4; return D3D_OK; }
    BYTE Indices() const { return elements[2].Type; }
};
struct FakeDevice {
    std::map<std::pair<DWORD, DWORD>, DWORD> stages, samplers;
    std::map<DWORD, DWORD> renderStates;
    std::map<DWORD, D3DMATRIX> transforms;
    FakeShader* program = nullptr;
    FakeDeclaration* declaration = nullptr;
    FakeDeclaration made{};
    int created = 0, told = 0;  // how often its state was changed
    int asked = 0;              // how often it was asked for a stage's or a sampler's

    HRESULT SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value) { ++told; stages[{stage, type}] = value; return D3D_OK; }
    HRESULT SetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value) { ++told; samplers[{sampler, type}] = value; return D3D_OK; }
    HRESULT GetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD* to) { ++asked; *to = stages[{stage, type}]; return D3D_OK; }
    HRESULT GetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD* to) { ++asked; *to = samplers[{sampler, type}]; return D3D_OK; }
    HRESULT GetVertexShader(FakeShader** to) { *to = program; if (program) program->AddRef(); return D3D_OK; }
    HRESULT GetVertexDeclaration(FakeDeclaration** to) { *to = declaration; declaration->AddRef(); return D3D_OK; }
    HRESULT SetVertexDeclaration(FakeDeclaration* to) { ++told; declaration = to; return D3D_OK; }
    HRESULT CreateVertexDeclaration(const D3DVERTEXELEMENT9* elements, FakeDeclaration** to) {
        ++created;
        std::memcpy(made.elements, elements, sizeof(made.elements));
        *to = &made;
        return D3D_OK;
    }
    HRESULT GetRenderState(D3DRENDERSTATETYPE state, DWORD* to) { *to = renderStates[state]; return D3D_OK; }
    HRESULT SetRenderState(D3DRENDERSTATETYPE state, DWORD value) { ++told; renderStates[state] = value; return D3D_OK; }
    HRESULT GetTransform(D3DTRANSFORMSTATETYPE state, D3DMATRIX* to) { *to = transforms[state]; return D3D_OK; }
    HRESULT SetTransform(D3DTRANSFORMSTATETYPE state, const D3DMATRIX* from) { ++told; transforms[state] = *from; return D3D_OK; }
};

// studiorender, as far as the functions go.
struct studiohdr_t { int numbones; };
struct matrix3x4_t { float rows[3][4]; };
namespace OptimizedModel {
struct BoneStateChangeHeader_t { int hardwareID, newBoneID; };
struct StripHeader_t {
    int numBoneStateChanges;
    BoneStateChangeHeader_t* changes;
    BoneStateChangeHeader_t* pBoneStateChange(int index) { return changes + index; }
};
}
struct studiomeshgroup_t { unsigned int m_Flags; int* m_pUniqueTris; int m_NumVertices; OptimizedModel::StripHeader_t* m_pStripData; };
constexpr int MATERIAL_VAR_NEEDS_SOFTWARE_SKINNING = 1;
struct IMaterial {
    bool software;
    bool NeedsSoftwareSkinning() const { return software; }
    void SetMaterialVarFlag(int, bool on) { software = on; }
};
namespace EngineLine { constexpr int StudioHdrOffset = 0x108, PoseToWorldOffset = 0xE8; }
using HWSkinDrawDynamicMeshFn = int* (*)(void*, void*, void*, studiomeshgroup_t*, int, float, IMaterial*, int);
struct BoneData { int bone_count; bool active; };
#define MAX_D3D9_BONES 256
#define HWSKIN_DBG(...) ((void)0)

struct FakeSwitch { bool on; bool GetBool() const { return on; } };
namespace GlobalConvars { static FakeSwitch *r_forcehwskin = nullptr, *r_hwskin_vtx_hw = nullptr; }

static FakeDevice* g_pD3DDevice = nullptr;
static thread_local EyeTexGen::Request g_eyeTexGenRequest;
static HRESULT (*g_OriginalDIP)(FakeDevice*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT) = nullptr;
static bool g_bInRenderFinal = true;
static BoneData g_BONEDATA = {-1, false};
static studiomeshgroup_t *g_automaticLargeMeshGroup = nullptr, *g_pCurrentDynamicFlexGroup = nullptr;
static bool g_programs = false, g_certified = true;
static const char* g_report = "";
static bool HardwareSkinningDebugEnabled() { return false; }
static bool HardwareSkinning_DrawnByPrograms() { return g_programs; }
static void ReportUnsafeAutomaticLargeMesh(const char* reason) { g_report = reason; }
static bool GetAutomaticLargeMeshPaletteCount(studiohdr_t* header, matrix3x4_t*, studiomeshgroup_t*, int& count) {
    count = header->numbones;
    return g_certified;
}
static void ComputeFinalBoneMatrix(int, studiohdr_t*, matrix3x4_t*, int, const matrix3x4_t&, bool, matrix3x4_t& result) { result = {}; }
static void ConvertBoneToD3DMatrix(const matrix3x4_t&, D3DMATRIX& result) { result = {}; }

#define IDirect3DDevice9 FakeDevice
#define IDirect3DVertexDeclaration9 FakeDeclaration
#define IDirect3DVertexShader9 FakeShader
#include "hooks.inl"
#undef IDirect3DDevice9
#undef IDirect3DVertexDeclaration9
#undef IDirect3DVertexShader9

using Values = std::map<std::pair<DWORD, DWORD>, DWORD>;

// Source's shader API as it treats the states an eye's draw needs (shaderapidx9.dll, the same in all three builds). It
// sends a state only when that differs from what it sent last, its own account, and never asks the device. A sampler that
// the last pass had off only takes note of its texture: the texture's modes are sent by the pass that turns the sampler
// on, which is after the shader's dynamic state and just before the draw.
struct ShaderApi {
    FakeDevice& device;
    Values stages, samplers;  // the account
    bool on[2] = {true, true}, clamped[2] = {};

    explicit ShaderApi(FakeDevice& to) : device(to) {
        for (const DWORD stage : {0u, 1u}) {
            Send(stages, device.stages, stage, D3DTSS_TEXCOORDINDEX, stage);
            Send(stages, device.stages, stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            Modes(stage);
        }
    }
    static void Send(Values& account, Values& to, DWORD stage, DWORD type, DWORD value) {
        const auto known = account.find({stage, type});
        if (known != account.end() && known->second == value) return;
        account[{stage, type}] = to[{stage, type}] = value;
    }
    void Modes(DWORD sampler) {
        for (const DWORD type : {D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV})
            Send(samplers, device.samplers, sampler, type, clamped[sampler] ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
    }
    // Before each material's shader: the transforms are off.
    void Begin() { for (const DWORD stage : {0u, 1u}) Send(stages, device.stages, stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE); }
    void Bind(DWORD sampler, bool clamps) {
        clamped[sampler] = clamps;
        if (on[sampler]) Modes(sampler);
    }
    void Transform(DWORD stage) { Send(stages, device.stages, stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2); }
    // The shader's pass: what the material's snapshot has different from the last one's, then its draws.
    void Pass(bool second, DWORD coordinates = 1, int strips = 1) {
        Send(stages, device.stages, 1, D3DTSS_TEXCOORDINDEX, coordinates);
        if (on[1] != second) {
            on[1] = second;
            if (second) Modes(1);
        }
        for (; strips; --strips) Hook_DrawIndexedPrimitive(&device, D3DPT_TRIANGLELIST, 0, 0, 3, 0, 1);
    }
    bool Knows() const {
        for (const auto* pair : {&stages, &samplers})
            for (const auto& state : *pair)
                if ((pair == &stages ? device.stages : device.samplers)[state.first] != state.second) return false;
        return true;
    }
};

// What the device had at the last draw, and how often there was one.
static Values g_stagesAtDraw, g_samplersAtDraw;
static int g_draws = 0;
static bool g_drawFails = false;
static HRESULT Record(FakeDevice* device, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT) {
    g_stagesAtDraw = device->stages;
    g_samplersAtDraw = device->samplers;
    ++g_draws;
    if (g_drawFails) RaiseException(0xE0000001, 0, 0, nullptr);
    return D3D_OK;
}
static bool ClampedAtDraw(DWORD sampler) {
    return g_samplersAtDraw[{sampler, D3DSAMP_ADDRESSU}] == D3DTADDRESS_CLAMP && g_samplersAtDraw[{sampler, D3DSAMP_ADDRESSV}] == D3DTADDRESS_CLAMP;
}
// What Remix knows an eye by, and what it draws one with: the iris projected and once, the white on the model's own
// coordinates.
static bool EyeAtDraw() {
    return g_stagesAtDraw[{1, D3DTSS_TEXCOORDINDEX}] == D3DTSS_TCI_CAMERASPACEPOSITION &&
           g_stagesAtDraw[{1, D3DTSS_TEXTURETRANSFORMFLAGS}] == D3DTTFF_COUNT2 && ClampedAtDraw(1) &&
           g_stagesAtDraw[{0, D3DTSS_TEXCOORDINDEX}] == 0 && g_stagesAtDraw[{0, D3DTSS_TEXTURETRANSFORMFLAGS}] == D3DTTFF_DISABLE &&
           g_samplersAtDraw[{0, D3DSAMP_ADDRESSU}] == D3DTADDRESS_WRAP && g_samplersAtDraw[{0, D3DSAMP_ADDRESSV}] == D3DTADDRESS_WRAP;
}

enum class Ends { Well, BeforeItsDraw, InItsDraw };
struct Eye {
    bool white, iris;  // which of its textures clamp
    DWORD coordinates;
    int strips;
    Ends ends;
};
// The fixes' eye shader (stdshader_dx6.dll+0xd7f5): its textures, the request, the pass, the request's end.
static void TracedEye(ShaderApi& engine, const Eye& eye) {
    engine.Begin();
    engine.Bind(0, eye.white);
    engine.Bind(1, eye.iris);
    RTX_SetEyeTexGenState(1);
    if (eye.ends == Ends::BeforeItsDraw) return;
    engine.Pass(true, eye.coordinates, eye.strips);
    RTX_SetEyeTexGenState(0);
}
// The hook around the engine's eyeball: an exception in the draw ends there.
static void Eyeball(ShaderApi& engine, const Eye& eye) {
    g_drawFails = eye.ends == Ends::InItsDraw;
    __try { TracedEye(engine, eye); }
    __except (EXCEPTION_EXECUTE_HANDLER) {}
    g_drawFails = false;
    EndEyeTexGen();
}

// Source's shader API must find the device as it left it, whatever an eye was drawn with: what it believes sent it does
// not send again. An iris that clamps then repeats, and an eye of Source's own shaders shows pieces of a second one.
static void Eyes() {
    for (int run = 0; run < 2 * 2 * 2 * 2 * 2 * 2 * 3 * 2; ++run) {
        int left = run;
        const auto next = [&left](int choices) { const int choice = left % choices; left /= choices; return choice; };
        const bool lastClamped = next(2) != 0, secondOn = next(2) != 0;  // what was drawn before the traced eyes
        const Eye eye{next(2) != 0, next(2) != 0, static_cast<DWORD>(next(2)), 1 + next(2), static_cast<Ends>(next(3))};
        const int eyes = 1 + next(2);

        FakeDevice device;
        ShaderApi engine(device);
        g_pD3DDevice = &device;
        g_OriginalDIP = &Record;
        device.told = 0;
        engine.Begin();
        engine.Bind(1, lastClamped);
        engine.Pass(true);
        engine.Begin();
        engine.Pass(secondOn);
        for (int drawn = 0; drawn < eyes; ++drawn) {
            EndEyeTexGen();  // the hook before every static group of a model
            g_draws = 0;
            Eyeball(engine, eye);
            Check(g_draws == (eye.ends == Ends::Well ? eye.strips : eye.ends == Ends::InItsDraw), "an eye's draw is lost");
            Check(!g_draws || EyeAtDraw(), "a traced eye has no iris projection");
            Check(engine.Knows(), "an eye leaves the device with states that Source's shader API does not know of");
        }
        // The renderer changes. The engine binds and draws as before, and no sampler repeats in between.
        const int told = device.told, asked = device.asked;
        for (int drawn = 0; drawn < 4; ++drawn) {
            EndEyeTexGen();
            engine.Begin();
            engine.Bind(0, false);
            engine.Bind(1, true);
            engine.Pass(true);
            Check(ClampedAtDraw(1), "an eye of Source's own shaders repeats its iris");
            EndEyeTexGen();  // the hook after every eyeball
        }
        Check(device.told == told && device.asked == asked, "a draw that is no traced eye's costs calls to the device");
        // Back in path tracing, a prop whose picture clamps and scrolls, several copies one after the other.
        for (int copy = 0; copy < 3; ++copy) {
            EndEyeTexGen();
            engine.Begin();
            engine.Bind(0, true);
            engine.Transform(0);
            engine.Pass(false);
            Check(ClampedAtDraw(0) && g_stagesAtDraw[{0, D3DTSS_TEXTURETRANSFORMFLAGS}] == D3DTTFF_COUNT2,
                "a prop is not drawn with what its material asks for");
        }
        Check(engine.Knows() && !g_eyeTexGenRequest.Pending(), "something is left of an eye");
        g_pD3DDevice = nullptr;
    }

    // An eye with the bones of the hooks: the rest of the draw hook has its turn, once.
    FakeDevice device;
    ShaderApi engine(device);
    g_pD3DDevice = &device;
    studiohdr_t header{1};
    g_PerStripState = {};
    g_PerStripState.active = g_PerStripState.rigidFlexOutput = true;
    g_PerStripState.numBones = g_PerStripState.totalStrips = 1;
    g_PerStripState.pStudioHdr = &header;
    device.told = 0;
    Eyeball(engine, {false, true, 1, 1, Ends::Well});
    Check(EyeAtDraw() && engine.Knows(), "an eye with bones has no iris projection");
    Check(g_PerStripState.currentStripIndex == 1 && device.transforms.size() == 1 && device.renderStates.size() == 2,
        "an eye's draw does not go through the rest of the draw hook once");
    // Two states differ from the engine's. Each is set and put back.
    Check(device.asked == 8 && device.told == 2 * 2 + 3, "an eye's draw costs more calls to the device than it has to");
    g_PerStripState = {};
    g_pD3DDevice = nullptr;
}

static FakeDeclaration Skinned() {
    return {{{0, 0, D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_POSITION, 0}, {0, 12, D3DDECLTYPE_FLOAT2, 0, D3DDECLUSAGE_BLENDWEIGHT, 0},
             {0, 20, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_BLENDINDICES, 0}, D3DDECL_END()}};
}
static BYTE g_drawnWith = D3DDECLTYPE_UNUSED;
static HRESULT Draw(FakeDevice* device, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT) {
    g_drawnWith = device->declaration->Indices();
    return D3D_OK;
}

// A vertex program takes a bone index as a colour and multiplies it by 255. Fixed-function skinning takes it as it is.
static void Indices() {
    FakeDevice device;
    FakeDeclaration declaration = Skinned();
    FakeShader program;
    device.declaration = &declaration;
    g_OriginalDIP = &Draw;
    g_PerStripState.numBones = 2;
    device.program = &program;
    Check(DrawAutomaticLargeMeshDIP(&device, D3DPT_TRIANGLELIST, 0, 0, 40000, 0, 1) == D3D_OK && g_drawnWith == D3DDECLTYPE_D3DCOLOR,
        "a vertex program gets bone indices 255 times too large");
    Check(device.told == 0 && device.created == 0 && program.references == 1 && declaration.references == 1,
        "the draw of a vertex program was not left alone");
    device.program = nullptr;
    Check(DrawAutomaticLargeMeshDIP(&device, D3DPT_TRIANGLELIST, 0, 0, 40000, 0, 1) == D3D_OK && g_drawnWith == D3DDECLTYPE_UBYTE4,
        "a traced draw does not get plain bone indices");
    Check(device.declaration == &declaration && declaration.references == 2 && device.made.references == 1,
        "the engine's declaration is not back after a traced draw");  // the memory of declarations holds one of each
}

struct Seen { int draws, lighting; bool software24, software25, material, marked; } g_seen;
static unsigned char g_config[0x40];
static int g_triangles = 7;
static int* StudioDraw(void*, void*, void*, studiomeshgroup_t* group, int lighting, float, IMaterial* material, int) {
    g_seen = {g_seen.draws + 1, lighting, (g_config[0x24] & 0x02) != 0, (g_config[0x25] & 0x0B) != 0, material->software, g_automaticLargeMeshGroup == group};
    return &g_triangles;
}

// Around a draw of 32,768 vertices or more: the software path stays shut for both, since it writes past the engine's
// buffers. Everything else is path tracing's.
static void Scope() {
    alignas(8) unsigned char studio[0x200] = {};
    studiohdr_t header{2};
    matrix3x4_t poses[2] = {};
    const auto put = [&](int at, void* value) { std::memcpy(studio + at, &value, sizeof(value)); };
    put(0x08, g_config);
    put(EngineLine::StudioHdrOffset, &header);
    put(EngineLine::PoseToWorldOffset, poses);
    studiomeshgroup_t group{OversizedSkinning::HardwareSkinned, nullptr, 40000};
    IMaterial material{true};
    int context = 0;
    FakeDevice device;
    const auto draw = [&](int lighting) {
        g_seen = {};
        g_report = "";
        device.told = 0;
        g_config[0x24] = 0x02;
        g_config[0x25] = 0x0B;
        material.software = true;
        int* result = DrawAutomaticLargeHardwareMesh(studio, &context, nullptr, &group, lighting, 1.0f, &material, 0, &StudioDraw);
        Check(g_config[0x24] == 0x02 && g_config[0x25] == 0x0B && material.software && !g_automaticLargeMeshGroup, "the engine's switches are not back");
        return result == &g_triangles;
    };
    const auto shut = [] { return g_seen.draws == 1 && !g_seen.software24 && !g_seen.software25 && !g_seen.material && g_seen.marked; };

    // Source's own shaders: no strip certificate, no device, not even a model draw that the hooks know of.
    g_programs = true;
    g_certified = false;
    g_bInRenderFinal = false;
    g_pD3DDevice = nullptr;
    for (const int lighting : {0, 2}) {
        Check(draw(lighting) && shut(), "a large mesh of Source's own shaders is not drawn, or on the software path");
        Check(g_seen.lighting == lighting, "Source's own shaders do not get the engine's lighting");
        Check(device.told == 0 && !*g_report, "the scope does more to a draw of Source's own shaders than it has to");
    }
    g_config[0x38] = 0x09;  // the statistics view, which draws by a path of its own
    Check(!draw(0) && !g_seen.draws && *g_report, "the statistics view writes past the engine's buffers");

    // Path tracing, as it was.
    g_programs = false;
    g_config[0x38] = 0;
    Check(!draw(1) && !g_seen.draws, "a traced large mesh without a device is drawn");
    g_pD3DDevice = &device;
    g_OriginalDIP = &Draw;
    g_bInRenderFinal = true;
    Check(!draw(1) && !g_seen.draws && *g_report, "a traced large mesh without a certificate is drawn");
    g_certified = true;
    Check(draw(1) && shut() && g_seen.lighting == 0 && !*g_report, "a traced large mesh is not drawn on the hardware path");
    Check(device.told == 4, "the bones of a traced draw are not put back");  // two matrices and the two blend states
    g_config[0x38] = 0x08;
    Check(!draw(1) && !g_seen.draws, "the statistics view writes past the engine's buffers with path tracing");
    g_config[0x38] = 0;
}

// r_forcehwskin and the software mesh files (.sw.vtx) are path tracing's. Source's own shaders get the engine's meshes and
// the file it asked for, models of one bone included.
static void Choices() {
    FakeSwitch forced{false}, hardwareFile{false};
    const auto expect = [](bool skinning, bool one, bool many, const char* what) {
        Check(HardwareSkinningForced() == skinning && ShouldKeepLegacyHardwareVtx(1) == one && ShouldKeepLegacyHardwareVtx(30) == many &&
              ShouldKeepLegacyHardwareVtx() == many, what);
    };
    for (const bool there : {false, true}) {
        if (there) { GlobalConvars::r_forcehwskin = &forced; GlobalConvars::r_hwskin_vtx_hw = &hardwareFile; }
        g_programs = false;
        forced.on = hardwareFile.on = false;
        expect(false, false, false, "path tracing without r_forcehwskin");
        forced.on = true;
        expect(there, false, false, "path tracing with r_forcehwskin");
        hardwareFile.on = true;
        expect(there, false, there, "path tracing with r_forcehwskin and r_hwskin_vtx_hw");
        forced.on = false;
        expect(false, false, false, "path tracing with r_hwskin_vtx_hw alone");
        g_programs = true;
        for (const bool on : {false, true}) {
            forced.on = on;
            expect(false, true, true, "Source's own shaders do not get the engine's meshes or files");
        }
        g_programs = false;
    }
}

int main() {
    Eyes();
    Indices();
    Scope();
    Choices();
    std::printf("PASS source draws\n");
    return 0;
}
