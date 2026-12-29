#pragma once

// The eye shaders' request for camera-space TexGen on the iris stage, kept until the draw it is for.
//
// The fixed-function Eyes_dx9 and EyeRefract_ff shaders (stdshader_dx6.dll) call RTX_SetEyeTexGenState(1) at the end
// of their dynamic state, and the tagged iris transform reaches Remix only if stage 1 still has camera-space TexGen
// at the draw. In between Source's shader API sends what the eye's pass has different from the last one's: the
// coordinates of a stage, and the address modes of a sampler that the last pass had off. So the draw hook puts an
// eye's states on the device just before the draw.
//
// And it takes them back right after it (the renderer-change patch). The shader API never asks the device. It sends a
// state only when that differs from what it sent last, so what is left behind its back stays: a sampler set to repeat
// let the next iris repeat that should clamp, and after a change of the renderer every eye of Source's own shaders.
//
// Standard C++ only (no Source SDK, no Windows SDK), so tests/eye_texgen_state_test.cpp builds it alone.

namespace EyeTexGen {

// Direct3D 9 values (d3d9types.h); HardwareSkinningHooks.cpp checks them against the SDK.
constexpr unsigned long kTexCoordIndex = 11;              // D3DTSS_TEXCOORDINDEX
constexpr unsigned long kTextureTransformFlags = 24;      // D3DTSS_TEXTURETRANSFORMFLAGS
constexpr unsigned long kCameraSpacePosition = 0x20000;   // D3DTSS_TCI_CAMERASPACEPOSITION
constexpr unsigned long kDisable = 0;                     // D3DTTFF_DISABLE
constexpr unsigned long kCount2 = 2;                      // D3DTTFF_COUNT2
constexpr unsigned long kAddressU = 1;                    // D3DSAMP_ADDRESSU
constexpr unsigned long kAddressV = 2;                    // D3DSAMP_ADDRESSV
constexpr unsigned long kWrap = 1;                        // D3DTADDRESS_WRAP
constexpr unsigned long kClamp = 3;                       // D3DTADDRESS_CLAMP

// What an eye is drawn with. Stage 0 is the sclera on the model's own UV0. Stage 1 is the projected iris, which must
// not tile outside [0,1].
struct State {
    bool sampler;  // a sampler's state; otherwise a texture stage's
    unsigned long stage, type, value;
};
constexpr State kEye[] = {
    {false, 0, kTexCoordIndex, 0},
    {false, 0, kTextureTransformFlags, kDisable},
    {true, 0, kAddressU, kWrap},
    {true, 0, kAddressV, kWrap},
    {false, 1, kTexCoordIndex, kCameraSpacePosition},
    {false, 1, kTextureTransformFlags, kCount2},
    {true, 1, kAddressU, kClamp},
    {true, 1, kAddressV, kClamp},
};
constexpr int kStates = sizeof(kEye) / sizeof(kEye[0]);

class Request {
public:
    // RTX_SetEyeTexGenState(enable): on until the shader, or a hook's safety net, turns it off.
    void Set(bool enable) { m_standing = enable; }
    bool Standing() const { return m_standing; }
    // The next draw is an eye's, and its states are not on the device yet.
    bool Pending() const { return m_standing && !m_applied; }

    // Just before a draw: while an eye shader's request stands, remember what the device has and set an eye's states.
    // Device is anything with GetTextureStageState(stage, type), SetTextureStageState(stage, type, value) and the same
    // for SamplerState. Returns whether it did.
    template <class Device>
    bool ApplyBeforeDraw(Device& device) {
        if (!Pending()) {
            return false;
        }
        for (int i = 0; i < kStates; ++i) {
            const State& eye = kEye[i];
            m_engine[i] = eye.sampler ? device.GetSamplerState(eye.stage, eye.type)
                                      : device.GetTextureStageState(eye.stage, eye.type);
            if (m_engine[i] != eye.value) Write(device, eye, eye.value);
        }
        m_applied = true;
        return true;
    }

    // Right after it: the device is as the shader API left it. The safety net asks too, for a draw that an exception ended.
    template <class Device>
    void TakeBackAfterDraw(Device& device) {
        if (!m_applied) return;
        m_applied = false;
        for (int i = 0; i < kStates; ++i) {
            if (m_engine[i] != kEye[i].value) Write(device, kEye[i], m_engine[i]);
        }
    }

private:
    template <class Device>
    static void Write(Device& device, const State& state, unsigned long value) {
        if (state.sampler) device.SetSamplerState(state.stage, state.type, value);
        else device.SetTextureStageState(state.stage, state.type, value);
    }

    bool m_standing = false;
    bool m_applied = false;
    unsigned long m_engine[kStates] = {};
};

}  // namespace EyeTexGen
