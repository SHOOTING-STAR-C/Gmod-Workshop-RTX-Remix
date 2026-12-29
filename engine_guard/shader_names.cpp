// Which programmable shader names a fixed material can stand for; see shader_names.h. The two libraries hold the same
// names in the public, dev and x86-64 builds.
#include "shader_names.h"

#include <algorithm>
#include <array>

namespace nl::engine_guard::shader_names {
namespace {

constexpr char fold(char c) noexcept { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; }

constexpr bool less(std::string_view a, std::string_view b) noexcept {
  return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                      [](char x, char y) { return fold(x) < fold(y); });
}

// The longer endings first: "_NoBump_DX8" ends in "_DX8" too.
constexpr std::string_view kLevels[] = {"_nobump_dx8", "_dx9_hdr", "_hdr_dx9", "_dx80", "_dx81", "_dx90", "_dx8", "_dx9"};

// By their base names, in order. A name that is missing here is drawn as a surface, as before the switch. Screen passes
// that name screenspace_general do not count: models and weapons name it too (ExoPBR), and what the game itself draws
// with it belongs to its HDR exposure, which rests with RTX.
constexpr std::array kHelpers = std::to_array<std::string_view>({
    "accumbuff4sample", "accumbuff5sample", "bik", "bloom", "blurfilterx", "blurfiltery", "color_projection",
    "colorcorrection", "debugmorphaccumulator", "debugmrttexture", "debugtextureview", "depthwrite", "downsample",
    "downsample_nohdr", "engine_post", "eyeglint", "floatcombine", "floatcombine_autoexpose", "floattoscreen",
    "floattoscreen_vanilla", "hdrcombineto16bit", "hdrselectrange", "hsl_filmgrain_pass1", "hsl_filmgrain_pass2",
    "hsv", "morphaccumulate", "morphweight", "motionblur", "occlusion", "sample4x4", "sample4x4_blend",
    "sfm_blurfilterx_shader", "sfm_blurfiltery_shader", "sfm_downsample_shader", "sfm_integercombine_shader",
    "shadowmodel", "showz", "warp", "writestencil", "yuv"});
static_assert(std::is_sorted(kHelpers.begin(), kHelpers.end()));

}  // namespace

bool Less::operator()(std::string_view a, std::string_view b) const noexcept { return less(a, b); }

std::string_view base(std::string_view name) noexcept {
  for (const auto level : kLevels) {
    if (name.size() <= level.size()) continue;
    const auto ending = name.substr(name.size() - level.size());
    if (!less(ending, level) && !less(level, ending)) return name.substr(0, name.size() - level.size());
  }
  return name;
}

bool helper(std::string_view name) noexcept {
  return std::binary_search(kHelpers.begin(), kHelpers.end(), base(name), less);
}

}  // namespace nl::engine_guard::shader_names
