"""DLSS frame generation keeps the UI in place (runtime patch 0094, ADR 0223): it is given the frame before its UI;
and the Remix menu and the HUD still draw into the presented image (runtime patch 0096).

Compiles and runs the handoff's unit test from the committed patches (MSVC, as the runtime builds it), and checks
that the patch fills the HUD-less copy at injection, blits it beside the frame generation back buffer with the back
buffer's own blit, and passes it to NGX only for a frame that filled it."""
from pathlib import Path
import re
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import runtime_patch_text as patches
from runtime_patch_unit import run_unit

REPO = Path(__file__).resolve().parents[2]
PATCHES = sorted((REPO / 'runtime' / 'patches').glob('0094-*.patch'))
HISTORY_PATCHES = sorted((REPO / 'runtime' / 'patches').glob('0216-*.patch'))
HANDOFF = 'src/dxvk/rtx_render/rtx_dlfg_hudless.h'
HISTORY = 'src/dxvk/rtx_render/rtx_gmod_dlfg_history.h'
TEST = 'tests/rtx/unit/test_dlfg_hudless.cpp'


def patch_text() -> str:
    if len(PATCHES) != 1:
        raise AssertionError(f'expected one runtime patch 0094, found {[p.name for p in PATCHES]}')
    return PATCHES[0].read_text(encoding='utf-8')


def file_block(patch: str, path: str) -> str:
    return patch.split(f'diff --git a/{path} b/{path}\n', 1)[1].split('\ndiff --git ', 1)[0]


def postimage(patch: str, path: str) -> str:
    """A file the patch creates, whole (one hunk from line 1 with every line added)."""
    block = file_block(patch, path)
    if 'new file mode' not in block.split('@@', 1)[0]:
        raise AssertionError(f'{path}: not a new file in the patch')
    header, body = block.split('@@', 2)[1:]
    match = re.search(r'\+1,(\d+)', header)
    count = int(match[1]) if match else 1
    lines = [line[1:] for line in body.splitlines()[1:] if line.startswith('+')]
    if len(lines) != count:
        raise AssertionError(f'{path}: hunk length mismatch ({len(lines)} != {count})')
    return '\n'.join(lines) + '\n'


def added_lines(patch: str, path: str) -> str:
    return '\n'.join(line[1:].rstrip('\r') for line in file_block(patch, path).splitlines()
                     if line.startswith('+') and not line.startswith('+++'))


class HudlessTests(unittest.TestCase):
    def test_the_handoffs_unit_test_from_the_patches(self):
        """As every patch leaves it: the handoff (0094), GMod's rule of consecutive copies (0216), and what came after."""
        self.assertRegex(run_unit(TEST, HANDOFF, HISTORY), r'PASS dlfg hudless: \d+ checks')

    def test_first_scene_and_missing_hudless_copies_use_the_rendered_frame(self):
        self.assertEqual(len(HISTORY_PATCHES), 1)
        changes = added_lines(HISTORY_PATCHES[0].read_text(encoding='utf-8'),
                              'src/dxvk/rtx_render/rtx_dlfg.cpp')
        self.assertIn('queued.valid() && env::isGarrysMod()', changes)
        self.assertIn('gmodDlfgStep<kDLFGMaxGPUFramesInFlight>(handoff, queued.frameId)', changes)
        self.assertLess(changes.index('queued.reset();'), changes.index('m_lastPresentFrameCount = queued.'))
        self.assertIn('queued.resetHistory = true;', changes)
        self.assertIn('!dlfg.hudless().has(present.frameInterpolation.frameId)', changes)
        self.assertIn('present.frameInterpolation.reset();', changes)

    def test_the_handoff_forgets_a_replaced_copy(self):
        handoff = postimage(patch_text(), HANDOFF)
        # A frame counts only for the copy it filled; a new or dropped copy forgets every frame.
        self.assertIn('if (frameId == kNoFrame || generation != m_generation || m_source == nullptr)', handoff)
        self.assertEqual(handoff.count('++m_generation;'), 2)
        self.assertEqual(handoff.count('forget();'), 3)  # the constructor, setSource and dropSource
        self.assertIn('m_frames[frameId % kCapacity].load(std::memory_order_acquire) == frameId', handoff)

    def test_injection_fills_the_copy_after_the_game_target(self):
        patch = patch_text()
        context = added_lines(patch, 'src/dxvk/rtx_render/rtx_context.cpp')
        self.assertIn('if (isDLFGEnabled()) {', context)
        for condition in ('hudless->info().extent == targetImage->info().extent',
                          'hudless->info().format == targetImage->info().format',
                          'hudless->info().sampleCount == VK_SAMPLE_COUNT_1_BIT'):
            self.assertIn(condition, context)
        self.assertIn('blitImageHelper(this, srcImage, hudless, VkFilter::VK_FILTER_NEAREST);', context)
        self.assertIn('hudlessHandoff.mark(m_device->getCurrentFrameId(), hudlessGeneration);', context)
        # The same image, the same blit as the game target's, and after it: no UI has been drawn yet.
        hunk = file_block(patch, 'src/dxvk/rtx_render/rtx_context.cpp')
        self.assertLess(hunk.index('blitImageHelper(this, srcImage, targetImage, VkFilter::VK_FILTER_NEAREST);'),
                        hunk.index('blitImageHelper(this, srcImage, hudless, VkFilter::VK_FILTER_NEAREST);'))

    def test_the_present_blits_the_copy_beside_the_back_buffer(self):
        swapchain = added_lines(patch_text(), 'src/d3d9/d3d9_swapchain.cpp')
        self.assertIn('UpdateDlfgHudless(swapImageView);', swapchain)
        # The back buffer's create info and sampled view, so a pixel without UI comes out identical.
        self.assertIn('DxvkImageCreateInfo info = backBuffer->info();', swapchain)
        self.assertIn('m_device->createImageView(m_dlfgHudless, backBufferView->info());', swapchain)
        self.assertIn('m_blitter->presentImage(m_context.ptr(), hudless, dstRect, m_dlfgHudlessView, srcRect);', swapchain)
        self.assertIn('m_dlfgPresenter->getHudlessView(imageIndex)', swapchain)
        self.assertIn('metaDLFG().hudless().dropSource(m_dlfgHudless);', swapchain)  # the destructor

    def test_frame_generation_gets_it_only_for_a_filled_frame(self):
        patch = patch_text()
        dlfg = added_lines(patch, 'src/dxvk/rtx_render/rtx_dlfg.cpp')
        self.assertIn('if (dlfg.hudless().has(present.frameInterpolation.frameId) && present.acquiredImageIndex < m_hudlessViews.size()) {', dlfg)
        self.assertIn('interpolateFrame(commandList, swapchainImage, present, fgInterpolateIndex, hudless);', dlfg)
        # Its barriers mirror the back buffer's: present layout to shader read for NGX, and back for the next blit.
        self.assertIn('VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,\n                                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);', dlfg)
        self.assertIn('VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,\n                                  VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);', dlfg)
        self.assertIn('DxvkDLFGImageBarrierSet<5> barriers;', dlfg)  # room for the fourth pre-evaluation barrier
        self.assertIn('"DLFG HUD-less"', dlfg)
        ngx = added_lines(patch, 'src/dxvk/rtx_render/rtx_ngx_wrapper.cpp')
        self.assertIn('ngxHudless = ViewToResourceVK(hudlessColorBuffer, false);', ngx)
        self.assertIn('evalParams.pHudless = &ngxHudless;', ngx)
        self.assertIn("'rtx_render/rtx_dlfg_hudless.h',", added_lines(patch, 'src/dxvk/meson.build'))
        self.assertIn("executable('test_dlfg_hudless'", added_lines(patch, 'tests/rtx/unit/meson.build'))


class AntiAliasedBackBufferTests(unittest.TestCase):
    """The game's anti-aliasing gives the back buffer several samples. Injection has one colour a pixel for its copy."""

    def test_every_back_buffer_has_a_copy_of_one_sample(self):
        live = patches.live_added_lines()['src/d3d9/d3d9_swapchain.cpp']
        self.assertEqual(live['    info.sampleCount = VK_SAMPLE_COUNT_1_BIT;'], 1)
        # Since 0216 GMod interpolates only frames that filled the copy. No kind of back buffer may go without one.
        self.assertEqual(live['    if (m_dlfgPresenter == nullptr || backBuffer == nullptr) {'], 1)
        self.assertEqual([line for line, count in live.items() if count > 0 and 'backBuffer->info().sampleCount' in line], [])


MENU_FIX = sorted((REPO / 'runtime' / 'patches').glob('0096-*.patch'))


class MenuUnderFrameGenerationTests(unittest.TestCase):
    """Runtime patch 0096: with frame generation on, Alt+X took the input but drew no Remix menu."""

    def test_the_hud_and_the_menu_draw_into_the_back_buffer(self):
        # The HUD and the Remix menu (ImGui_ImplDxvk::RenderDrawData) bind no target of their own: they draw into the
        # one the last blit leaves bound. The HUD-less copy's blit therefore comes before the back buffer's, never
        # between it and them (0094 had it after: the menu went into the copy, which is never shown).
        if len(MENU_FIX) != 1:
            raise AssertionError(f'expected one runtime patch 0096, found {[p.name for p in MENU_FIX]}')
        block = file_block(MENU_FIX[0].read_text(encoding='utf-8'), 'src/d3d9/d3d9_swapchain.cpp')
        first, last = block.split('\n@@', 1)[1], block.rsplit('\n@@', 1)[1]
        self.assertNotEqual(first, last)  # two hunks: the blit leaves its place, and comes back after the copy's
        # The first hunk takes the back buffer's blit away from before the HUD-less copy's block.
        self.assertLess(first.index('-        m_imageViews.at(imageIndex), dstRect,'),
                        first.index('// NV-DXVK start: HUD-less frame generation input (GMod)'))
        # The last puts it after that block's end and before the HUD and the menu.
        after = '\n'.join(line[1:] for line in last.splitlines()[1:] if line[:1] in (' ', '+'))
        self.assertLess(after.index('// NV-DXVK end'), after.index('m_imageViews.at(imageIndex), dstRect,'))
        self.assertLess(after.index('m_imageViews.at(imageIndex), dstRect,'), after.index('if (m_hud != nullptr)'))
        self.assertIn('+        m_imageViews.at(imageIndex), dstRect,', last)


if __name__ == '__main__':
    unittest.main()
