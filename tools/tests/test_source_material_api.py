"""What the runtime asks of the engine guard about a draw's material: one header in two places (ADR 0658)."""
import re
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
API = 'src/dxvk/rtx_render/rtx_source_material_api.h'


def patch_text() -> str:
    found = sorted((REPO / 'runtime' / 'patches').glob('0252-*.patch'))
    if len(found) != 1:
        raise AssertionError(f'expected one runtime patch 0252, found {[p.name for p in found]}')
    return found[0].read_text(encoding='utf-8')


def added(patch: str, path: str) -> str:
    """The lines a patch adds to a file: all of it when the patch makes the file."""
    block = patch.split(f'diff --git a/{path} b/{path}\n', 1)[1].split('\ndiff --git ', 1)[0]
    body = block.split('\n@@', 1)[1].split('\n')[1:]
    return '\n'.join(line[1:] for line in body if line.startswith('+')) + '\n'


class SourceMaterialApi(unittest.TestCase):
    def test_the_guard_has_the_header_of_the_runtime(self):
        copy = (REPO / 'engine_guard' / 'rtxmaterial_api.h').read_text(encoding='utf-8').replace('\r\n', '\n')
        self.assertEqual(copy, added(patch_text(), API))

    def test_the_guard_calls_what_the_runtime_exports(self):
        exports = re.findall(r'^\s*(rtxmaterial_\w+)$', added(patch_text(), 'src/d3d9/d3d9.def'), re.M)
        self.assertEqual(sorted(exports), ['rtxmaterial_GetApiVersion', 'rtxmaterial_SetDescribeDraw'])
        caller = (REPO / 'engine_guard' / 'source_material.cpp').read_text(encoding='utf-8')
        self.assertEqual(sorted(re.findall(r'GetProcAddress\(runtime, "(\w+)"\)', caller)), sorted(exports))

    def test_without_an_answer_a_tint_follows_the_alpha(self):
        # An older engine guard, or another build of the game: what the runtime did before.
        source = added(patch_text(), 'src/dxvk/rtx_render/rtx_fork_source_material.cpp')
        before_asking = source.split('describe(&draw)', 1)[0]
        self.assertIn('material.isTextureFactorMasked = true;', before_asking)
        self.assertIn('drawCall.eyePupilDilation = kPaintedDilation;', before_asking)


if __name__ == '__main__':
    unittest.main()
