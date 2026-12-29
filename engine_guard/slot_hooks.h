#pragma once
// Functions in the virtual tables of the game's objects, replaced together: all of them, or none.
#include <windows.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

namespace nl::engine_guard::slot_hooks {

struct Hook {
  void** address = nullptr;
  void* original = nullptr;
  void* replacement = nullptr;

  // One pointer, and only when it is still what it was. The page gets its protection back.
  bool swap(bool install) const noexcept {
    DWORD old = 0;
    if (!VirtualProtect(address, sizeof(void*), PAGE_READWRITE, &old)) return false;
    auto* const expected = install ? original : replacement;
    const auto found = InterlockedCompareExchangePointer(address, install ? replacement : original, expected);
    DWORD ignored = 0;
    VirtualProtect(address, sizeof(void*), old, &ignored);
    return found == expected;
  }
};
inline Hook hook(void* object, std::size_t index, void* replacement) noexcept {
  auto* const address = *static_cast<void***>(object) + index;
  return {address, *address, replacement};
}
// Whether all of them could be replaced now. Each pointer is written over itself.
inline bool replaceable(std::span<const Hook> hooks) noexcept {
  return std::ranges::all_of(hooks, [](Hook item) {
    item.replacement = item.original;
    return item.swap(true);
  });
}

template <std::size_t Most>
class Set {
 public:
  // When one of them cannot be replaced, those before it get their functions back.
  bool add(std::span<const Hook> hooks) noexcept {
    const auto before = count_;
    for (const auto& item : hooks) {
      if (count_ < Most && item.swap(true)) {
        hooks_[count_++] = item;
        continue;
      }
      undo(before);
      return false;
    }
    return true;
  }
  void undo(std::size_t keep = 0) noexcept {
    while (count_ > keep) hooks_[--count_].swap(false);
  }

 private:
  std::array<Hook, Most> hooks_{};
  std::size_t count_ = 0;
};

}  // namespace nl::engine_guard::slot_hooks
