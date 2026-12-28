"""Keep the shipped focus pass and its two sets of controls in agreement."""
from pathlib import Path
import re
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import runtime_patch_text as patches

RENDER = 'src/dxvk/rtx_render/'
SHADERS = 'src/dxvk/shaders/rtx/pass/post_fx/'
MENU = patches.REPO / 'companion/nativeloader/lua/autorun/client/nativeloader_menu.lua'


class DepthOfFieldTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.patch = patches.read(patches.one_patch(210))
        cls.host = patches.postimage(cls.patch, RENDER + 'rtx_fork_depth_of_field.cpp')
        cls.shader = patches.postimage(cls.patch, SHADERS + 'fork_depth_of_field.comp.slang')

    def test_option_names_and_slider_limits_match_the_built_runtime(self):
        options = patches.postimage(self.patch, RENDER + 'rtx_fork_depth_of_field.h')
        doc = patches.added_lines(self.patch, 'RtxOptions.md')
        menu = MENU.read_text(encoding='utf-8')
        for key, kind, default, limits in (
            ('enableDepthOfField', 'bool', 'False', ''),
            ('depthOfFieldAutoFocus', 'bool', 'True', ''),
            ('depthOfFieldFocusDistance', 'float', '128', '1|8192'),
            ('depthOfFieldRadius', 'float', '6', '0|16'),
        ):
            self.assertIn(f'RTX_OPTION_ARGS("rtx.postfx", {kind}, {key}, ', options)
            self.assertIn(f'|rtx.postfx.{key}|{kind}|{default}|{limits}|', doc)
            row = next(line for line in menu.splitlines() if f'"rtx.postfx.{key}"' in line)
            if limits:
                self.assertIn('{ ' + limits.replace('|', ', ') + ', ', row)
                self.assertIn(', ' + default + ' }', row)
            else:
                self.assertIn('"bool"', row)
        for language in ('zh-CN', 'zh-TW', 'ja', 'ko', 'fr', 'ru'):
            added = patches.added_lines(self.patch, f'i18n/{language}.po')
            self.assertEqual(7, len(re.findall(r'^msgstr "[^"]+"', added, re.M)), language)

    def test_dispatch_skips_disabled_and_special_views(self):
        context = patches.file_block(self.patch, RENDER + 'rtx_context.cpp')
        self.assertLess(context.index('dispatchDepthOfField('), context.index('dispatchBloom('))
        read = self.host.index('postFxColor()')
        for gate in ('!DxvkPostFx::enable()', '!Options::enableDepthOfField()', 'metaVr().active()',
                     'metaPoster().holdsEffects()', 'depthOfFieldRadius() > 0'):
            self.assertLess(self.host.index(gate), read, gate)
        self.assertIn('postFxScratch().resource(Resources::AccessType::Write)', self.host)
        self.assertLess(self.host.index('ctx.dispatch('), self.host.index('advancePostFxColor()'))

    def test_depth_coordinates_and_viewmodel_mask(self):
        args = patches.postimage(self.patch, SHADERS + 'fork_depth_of_field.h')
        self.assertIn('primaryLinearViewZ', self.host)
        self.assertIn('primarySurfaceFlags', self.host)
        for binding in re.findall(r'^#define (DOF_\w+)\s+\d+', args, re.M):
            self.assertIn(binding, self.host)
            self.assertIn(binding, self.shader)
        self.assertLess(self.shader.index('GroupMemoryBarrierWithGroupSync()'),
                        self.shader.index('pixel >= cb.imageSize'))
        self.assertIn('cb.guideSize - 1', self.shader)
        self.assertIn('viewModel(centre)', self.shader)
        self.assertIn('viewModel(guide)', self.shader)
        self.assertIn('OutputColor[pixel] = source', self.shader)
