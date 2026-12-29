// Regression for eye_texgen_state.h (patch 13, eye-texgen; the renderer-change patch): the eye shaders' TexGen request is
// on the device for the eye's draw, after Source's shader API has overwritten stage 1, and nothing of it is left after
// that draw. A draw without a request is never touched.
// Builds alone: cl /EHsc /std:c++17 /W4 /WX /UNDEBUG /DWIN32_LEAN_AND_MEAN /DNOMINMAX eye_texgen_state_test.cpp
#include <windows.h>
#include <d3d9.h>

#include <cstdio>
#include <cstdlib>
#include <map>
#include <utility>

#include "../source/eye_texgen_state.h"

static_assert(EyeTexGen::kTexCoordIndex == D3DTSS_TEXCOORDINDEX, "D3DTSS_TEXCOORDINDEX");
static_assert(EyeTexGen::kTextureTransformFlags == D3DTSS_TEXTURETRANSFORMFLAGS, "D3DTSS_TEXTURETRANSFORMFLAGS");
static_assert(EyeTexGen::kCameraSpacePosition == D3DTSS_TCI_CAMERASPACEPOSITION, "D3DTSS_TCI_CAMERASPACEPOSITION");
static_assert(EyeTexGen::kDisable == D3DTTFF_DISABLE, "D3DTTFF_DISABLE");
static_assert(EyeTexGen::kCount2 == D3DTTFF_COUNT2, "D3DTTFF_COUNT2");
static_assert(EyeTexGen::kAddressU == D3DSAMP_ADDRESSU, "D3DSAMP_ADDRESSU");
static_assert(EyeTexGen::kAddressV == D3DSAMP_ADDRESSV, "D3DSAMP_ADDRESSV");
static_assert(EyeTexGen::kWrap == D3DTADDRESS_WRAP, "D3DTADDRESS_WRAP");
static_assert(EyeTexGen::kClamp == D3DTADDRESS_CLAMP, "D3DTADDRESS_CLAMP");

namespace {

int g_checks = 0;

void Check(bool condition, const char* what) {
    ++g_checks;
    if (!condition) {
        std::printf("FAIL %s\n", what);
        std::exit(1);
    }
}

using States = std::map<std::pair<unsigned long, unsigned long>, unsigned long>;

// A device that keeps the stage and sampler states it is given and counts what it is asked and told.
struct FakeDevice {
    States stages = {{{0, D3DTSS_TEXCOORDINDEX}, 0}, {{0, D3DTSS_TEXTURETRANSFORMFLAGS}, D3DTTFF_DISABLE},
                     {{1, D3DTSS_TEXCOORDINDEX}, 1}, {{1, D3DTSS_TEXTURETRANSFORMFLAGS}, D3DTTFF_DISABLE}};
    States samplers = {{{0, D3DSAMP_ADDRESSU}, D3DTADDRESS_WRAP}, {{0, D3DSAMP_ADDRESSV}, D3DTADDRESS_WRAP},
                       {{1, D3DSAMP_ADDRESSU}, D3DTADDRESS_WRAP}, {{1, D3DSAMP_ADDRESSV}, D3DTADDRESS_WRAP}};
    int reads = 0, writes = 0;

    unsigned long GetTextureStageState(unsigned long stage, unsigned long type) { ++reads; return stages.at({stage, type}); }
    unsigned long GetSamplerState(unsigned long stage, unsigned long type) { ++reads; return samplers.at({stage, type}); }
    void SetTextureStageState(unsigned long stage, unsigned long type, unsigned long value) {
        ++writes;
        stages.at({stage, type}) = value;
    }
    void SetSamplerState(unsigned long stage, unsigned long type, unsigned long value) {
        ++writes;
        samplers.at({stage, type}) = value;
    }

    // What the stages hold at a draw is what Remix reads.
    bool Eye() const {
        return stages.at({1, D3DTSS_TEXCOORDINDEX}) == D3DTSS_TCI_CAMERASPACEPOSITION &&
               stages.at({1, D3DTSS_TEXTURETRANSFORMFLAGS}) == D3DTTFF_COUNT2 &&
               samplers.at({1, D3DSAMP_ADDRESSU}) == D3DTADDRESS_CLAMP &&
               samplers.at({1, D3DSAMP_ADDRESSV}) == D3DTADDRESS_CLAMP &&
               stages.at({0, D3DTSS_TEXCOORDINDEX}) == 0 &&
               stages.at({0, D3DTSS_TEXTURETRANSFORMFLAGS}) == D3DTTFF_DISABLE &&
               samplers.at({0, D3DSAMP_ADDRESSU}) == D3DTADDRESS_WRAP &&
               samplers.at({0, D3DSAMP_ADDRESSV}) == D3DTADDRESS_WRAP;
    }
};

}  // namespace

int main() {
    // No request: a draw changes nothing, and asks nothing.
    {
        EyeTexGen::Request request;
        FakeDevice device;
        Check(!request.Pending() && !request.Standing(), "a new request is off");
        Check(!request.ApplyBeforeDraw(device), "no write without a request");
        request.TakeBackAfterDraw(device);
        Check(device.reads == 0 && device.writes == 0, "no device call without a request");
    }

    // Whatever Source's shader API has sent before the draw, each of the eight states in turn and all of them: the draw
    // has an eye's, and after it the device has the API's again.
    for (unsigned differs = 0; differs < 256; ++differs) {
        EyeTexGen::Request request;
        FakeDevice device;
        request.Set(true);
        int others = 0;
        for (int i = 0; i < EyeTexGen::kStates; ++i) {
            const auto& state = EyeTexGen::kEye[i];
            const bool other = ((differs >> i) & 1) != 0;
            others += other;
            (state.sampler ? device.samplers : device.stages).at({state.stage, state.type}) = other ? 5 + i : state.value;
        }
        const States stages = device.stages, samplers = device.samplers;
        for (int strip = 0; strip < 2; ++strip) {  // every draw while the request stands
            device.reads = device.writes = 0;
            Check(request.Pending() && request.ApplyBeforeDraw(device), "the request writes");
            Check(device.Eye(), "an eye's states at the draw");
            Check(!request.Pending() && !request.ApplyBeforeDraw(device), "a draw inside the draw is not the eye's");
            request.TakeBackAfterDraw(device);
            Check(device.stages == stages && device.samplers == samplers, "the shader API's states after the draw");
            Check(device.reads == EyeTexGen::kStates && device.writes == 2 * others, "only what differs is written");
            request.TakeBackAfterDraw(device);
            Check(device.writes == 2 * others, "and once");
        }
        request.Set(false);
        Check(!request.Pending() && !request.ApplyBeforeDraw(device) && device.reads == EyeTexGen::kStates,
            "nothing once it ends");
    }

    // A draw that an exception ended: the safety net takes the states back and ends the request, and the next one works.
    {
        EyeTexGen::Request request;
        FakeDevice device;
        const States stages = device.stages, samplers = device.samplers;
        request.Set(true);
        request.ApplyBeforeDraw(device);
        Check(request.Standing(), "the net sees the request");
        request.TakeBackAfterDraw(device);
        request.Set(false);
        Check(device.stages == stages && device.samplers == samplers && !request.Standing(), "the net leaves nothing");
        request.Set(true);
        Check(request.Pending() && request.ApplyBeforeDraw(device) && device.Eye(), "the next eye has its states");
    }

    // Requests are per object: the module keeps one per thread, so another thread's draws never see this one.
    {
        EyeTexGen::Request renderThread, mainThread;
        FakeDevice device;
        renderThread.Set(true);
        Check(!mainThread.ApplyBeforeDraw(device) && device.reads == 0, "another request is unaffected");
    }

    std::printf("PASS eye texgen: %d checks\n", g_checks);
    return 0;
}
