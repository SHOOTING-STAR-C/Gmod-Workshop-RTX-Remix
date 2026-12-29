"""The runtime's D3D9 device with Source's shaders: the constants its materials need, and the game builds it is not for."""
import json
from pathlib import Path
import re
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import runtime_patch_text as patches
from runtime_patch_unit import run_unit

CONSTANTS = 'src/d3d9/d3d9_source_constants.h'
MARKER = 'src/d3d9/d3d9_source_marker.h'
GUARD = patches.REPO / 'engine_guard/render_recipes.cpp'
RECIPES = patches.REPO / 'packages/fixes/recipes/render-recipes.json'
WRITER = patches.REPO / 'engine_guard/source_marker.cpp'


def hunk_with(path: str, text: str) -> str:
    """The new side of the hunk that adds `text` to a file, from the last patch that does."""
    for patch in reversed(patches.patch_paths()):
        for _, body in patches.hunks(patches.file_blocks(patches.read(patch)).get(path, '')):
            if any(line.startswith('+') and text in line for line in body):
                return '\n'.join(line[1:] for line in body if line[0] in ' +')
    raise AssertionError(f'no runtime patch adds {text!r} to {path}')


def byte_list(source: str, name: str) -> bytes:
    found = re.search(re.escape(name) + r'\s*=\s*\{([^}]*)\}', source)
    if not found:
        raise AssertionError(f'no bytes named {name}')
    return bytes(int(value, 16) for value in re.findall(r'0x([0-9a-fA-F]{1,2})\b', found[1]))


class SourceDeviceTests(unittest.TestCase):
    def order(self, text, *parts):
        at = -1
        for part in parts:
            found = text.find(part, at + 1)
            self.assertNotEqual(found, -1, f'missing, or out of order: {part}')
            at = found

    def test_constants_are_put_back_where_the_code_occurs_once(self):
        """The fork's own test on a made-up DLL: one place in its code, or nothing is written."""
        self.assertIn('Source shader constants passed', run_unit('tests/rtx/unit/test_source_constants.cpp', CONSTANTS))

    def test_a_marker_counts_for_one_build_of_the_game(self):
        """The fork's own test: sizes, time stamps, cut-off and foreign files, and what of the reason reaches the log."""
        self.assertIn('Source shader marker passed', run_unit('tests/rtx/unit/test_source_marker.cpp', MARKER))

    def test_runtime_guard_and_recipe_mean_the_same_bytes(self):
        header = patches.rebuilt(CONSTANTS)
        skipped, start = byte_list(header, 'kSkippedComparison'), byte_list(header, 'kComparisonStart')
        self.assertEqual((len(skipped), len(start)), (32, 3))
        guard = GUARD.read_text(encoding='utf-8')
        guard = guard[guard.index('Outcome shader_constants('):]
        self.assertEqual(byte_list(guard, 'compare[]'), skipped)
        self.assertEqual(byte_list(guard, 'original[]'), start)
        recipes = [recipe for group in json.loads(RECIPES.read_text(encoding='utf-8'))['sets']
                   for recipe in group['patches'] if recipe['name'].startswith('shader_constants_return_0')]
        self.assertEqual(len(recipes), 2)  # the x86-64 branch, and the others
        for recipe in recipes:
            self.assertEqual(bytes.fromhex(recipe['find']), start + skipped[3:5], recipe['name'])
            self.assertEqual(bytes.fromhex(recipe['replace']), skipped[:3], recipe['name'])
            self.assertEqual(recipe['offset'], 0, recipe['name'])

    def test_the_device_restores_them_as_it_is_created(self):
        """In the constructor, so before the game can set a constant, and only on a device with Source's shaders."""
        self.order(hunk_with('src/d3d9/d3d9_device.cpp', 'gmod::restoreConstantUploads('), 'm_rtx.Initialize();',
                   'if (m_d3d9Options.gmodSourceShaders) {', 'gmod::restoreConstantUploads(::GetModuleHandleW(L"shaderapidx9.dll"))')

    def test_a_refused_build_gets_the_device_without_shaders(self):
        """Shader model 0 before the other two shader options take their default from it, for the interface and the device."""
        options = hunk_with('src/d3d9/d3d9_options.cpp', '&& areSourceShadersRefused()')
        self.order(options, '("d3d9.shaderModel",', '("d3d9.gmodSourceShaders", false);', '&& areSourceShadersRefused()) {',
                   'this->gmodSourceShaders = false;', 'this->shaderModel = 0;', '("d3d9.psShaderModel",')
        # One answer for the whole process, and none before the game's own two DLLs are there.
        decision = hunk_with('src/d3d9/d3d9_options.cpp', 'static bool areSourceShadersRefused()')
        self.order(decision, 'static std::optional<bool> s_refused;', 'if (s_refused) {', 'L"shaderapidx9.dll"',
                   'L"materialsystem.dll"', 'return false;', 'gmod::refusedReason(', 's_refused = reason.has_value();')

    def test_the_guard_writes_what_the_runtime_reads(self):
        """The file's place, and every member that has to agree. The runtime ignores the others."""
        reader, writer = patches.rebuilt(MARKER), WRITER.read_text(encoding='utf-8')
        self.assertIn('L"garrysmod" / L"data" / L"native-loader" / L"source-shaders.json"', reader)
        self.assertIn('garrysmod + L"\\\\data\\\\native-loader\\\\source-shaders.json"', writer)
        text = writer[writer.index('std::string numbers('):writer.index('std::optional<Note> parse(')]
        written = set(re.findall(r'\\"([\w.]+)\\":', text))
        read = {name for path in re.findall(r'\{ "([\w./]+)", ', reader) for name in path.split('/')}
        self.assertEqual(read, {'schema', 'refused', 'files', 'materialsystem.dll', 'shaderapidx9.dll', 'size', 'timestamp'})
        self.assertLessEqual(read | {'reason'}, written)
        self.assertIn('{\\"schema\\":1,\\"refused\\":true,', text)


if __name__ == '__main__':
    unittest.main()
