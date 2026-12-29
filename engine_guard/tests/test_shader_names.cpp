// The names that only the stdshader_dx8.dll and the stdshader_dx9.dll of the public, dev and x86-64 builds have: all of
// them, with what each one stands for while RTX is selected.
#include "nl_test.h"
#include "shader_names.h"

#include <iterator>
#include <map>
#include <set>
#include <string_view>

namespace names = nl::engine_guard::shader_names;
namespace {
// Forms of a shader that the fixed libraries have by its plain name.
constexpr std::string_view kForms[] = {
    "BufferClearObeyStencil_DX8", "BufferClearObeyStencil_DX9", "Cable_DX8", "Cable_DX9", "Cloud_dx8",
    "Cloud_dx9", "Core_DX80", "Core_DX90", "DecalBaseTimesLightmapAlphaBlendSelfIllum_DX8",
    "DecalBaseTimesLightmapAlphaBlendSelfIllum_DX9", "DecalModulate_dx9", "EyeRefract_dx9", "Eyes_dx8",
    "FilmDust_dx8", "FilmDust_dx9", "FilmGrain_dx8", "FilmGrain_dx9", "IntroScreenSpaceEffect_dx80",
    "LightmappedGeneric_DX8", "LightmappedGeneric_NoBump_DX8", "Modulate_DX8", "Modulate_DX9",
    "MonitorScreen_DX8", "MonitorScreen_DX9", "ParticleSphere_DX8", "ParticleSphere_DX9", "Portal_DX80",
    "Portal_DX90", "Predator_DX80", "Refract_DX80", "Refract_DX90", "Shadow_DX8", "ShadowBuild_DX8",
    "ShadowBuild_DX9", "ShatteredGlass_DX8", "Sky_DX9", "Sky_HDR_DX9", "Sprite_DX8", "Sprite_DX9",
    "Spritecard_DX8", "Teeth_DX8", "Teeth_DX9", "UnlitGeneric_DX8", "UnlitTwoTexture_DX8",
    "UnlitTwoTexture_DX9", "VertexLitGeneric_DX8", "VertexLitGeneric_NoBump_DX8", "VortWarp_dx8",
    "VortWarp_DX9", "Water_DX80", "Water_DX81", "Water_DX90", "Water_DX9_HDR", "WindowImposter_DX80",
    "WindowImposter_DX90", "WorldTwoTextureBlend_DX8", "WorldVertexTransition_DX8", "WorldVertexTransition_DX9",
    "WriteZ_DX8", "WriteZ_DX9"};
// Screen passes and engine helpers: they keep their programs.
constexpr std::string_view kHelpers[] = {
    "accumbuff4sample", "accumbuff5sample", "bik", "Bik_dx80", "Bik_dx81", "Bloom", "BlurFilterX",
    "BlurFilterX_DX80", "BlurFilterY", "BlurFilterY_DX80", "color_projection", "ColorCorrection",
    "DebugMorphAccumulator", "DebugMRTTexture", "DebugTextureView", "DebugTextureView_dx9", "DepthWrite",
    "Downsample", "Downsample_nohdr", "Downsample_nohdr_DX80", "Engine_Post", "Engine_Post_dx9", "EyeGlint",
    "EyeGlint_dx9", "floatcombine", "floatcombine_autoexpose", "floattoscreen", "floattoscreen_vanilla",
    "HDRCombineTo16Bit", "HDRSelectRange", "hsl_filmgrain_pass1", "hsl_filmgrain_pass2", "HSV",
    "MorphAccumulate", "MorphAccumulate_DX9", "MorphWeight", "MorphWeight_DX9", "MotionBlur", "MotionBlur_dx9",
    "Occlusion", "Occlusion_DX8", "Occlusion_DX9", "Sample4x4", "Sample4x4_Blend", "sfm_blurfilterx_shader",
    "sfm_blurfiltery_shader", "sfm_downsample_shader", "sfm_integercombine_shader", "ShadowModel",
    "ShadowModel_DX8", "ShadowModel_DX9", "showz", "warp", "WriteStencil", "WriteStencil_DX8",
    "WriteStencil_DX9", "YUV"};
// Surfaces of models and of the world without a fixed form: Remix traces the fixed Wireframe's base texture. A model of
// an ExoPBR pack names screenspace_general_8tex itself.
constexpr std::string_view kSurfaces[] = {
    "AfterShock", "Aftershock_dx9", "Cloak", "Cloak_DX90", "Detail", "Ghostrobo", "GooInGlass", "JellyFish",
    "Lightmapped_4WayBlend", "LightmappedGeneric_Decal", "LightmappedReflective", "LightmappedReflective_DX90",
    "Overlay_Fit", "ParticleLitGeneric_DX9", "PortalRefract", "PortalRefract_dx8", "PortalRefract_dx9",
    "screenspace_general", "screenspace_general_8tex", "screenspace_general_dx8", "screenspace_general_dx9",
    "SolidEnergy", "SolidEnergy_dx9", "TreeLeaf", "VolumeClouds", "VolumeClouds_dx9", "WorldVertexAlpha",
    "WorldVertexAlpha_DX8"};
}  // namespace

TEST_CASE("shader names: a form written for a hardware level is the plain shader") {
  static_assert(std::size(kForms) + std::size(kHelpers) + std::size(kSurfaces) == 145);
  for (const auto name : kForms) {
    const auto plain = names::base(name);
    CHECK(plain.size() < name.size());
    CHECK(name.starts_with(plain));
    CHECK(plain.find("DX") == plain.npos && plain.find("_dx") == plain.npos && plain.find("NoBump") == plain.npos);
    CHECK(!names::helper(name));
  }
  CHECK(names::base("LightmappedGeneric_NoBump_DX8") == "LightmappedGeneric");
  CHECK(names::base("Water_DX9_HDR") == "Water");
  CHECK(names::base("Sky_HDR_DX9") == "Sky");
  CHECK(names::base("refract_dx90") == "refract");
  for (const std::string_view whole : {"UnlitGeneric", "Wireframe_DX6", "_dx9", "", "Water_DX60"}) CHECK(names::base(whole) == whole);
}

TEST_CASE("shader names: helpers keep their programs, surfaces do not") {
  for (const auto name : kHelpers) CHECK(names::helper(name));
  for (const auto name : kSurfaces) CHECK(!names::helper(name));
  CHECK(names::helper("DEPTHWRITE"));
  CHECK(!names::helper("DepthWrites"));
  CHECK(!names::helper("a shader of a later build"));
}

TEST_CASE("shader names: one order, whatever the case") {
  std::map<std::string_view, int, names::Less> map{{"UnlitGeneric", 1}, {"Water", 2}};
  CHECK(map.find("unlitgeneric") != map.end() && map.find("WATER")->second == 2);
  CHECK(map.find(std::string_view("Water_DX90").substr(0, 5)) != map.end());
  CHECK(map.find("Unlit") == map.end() && map.find("UnlitGenerics") == map.end());
  std::set<std::string_view, names::Less> all(std::begin(kForms), std::end(kForms));
  all.insert(std::begin(kHelpers), std::end(kHelpers));
  all.insert(std::begin(kSurfaces), std::end(kSurfaces));
  CHECK(all.size() == 145);
}
