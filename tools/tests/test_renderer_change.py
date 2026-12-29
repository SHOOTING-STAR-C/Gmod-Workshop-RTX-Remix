"""What a live change of the renderer asks of the RTX fixes' native module: its native patch renderer-change. The patch's
complete files, the places that must not be forgotten, and the module's own sources run without the game: 24 changes of the
renderer with a worker at work, Source's own shaders drawn through the skinning hooks, and the texture tracker beside the one
from before the patch where the renderer never changes."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest

from test_fixes_native_inputs import LICENSES, REPO, VS
from test_lua_guards import folders, newest

FOLDER = LICENSES / 'renderer-change'
PATCH = FOLDER / 'renderer-change.patch'
SCRATCH = REPO / 'out/tmp'
# The source tree the patch goes on, and with it.
BEFORE, AFTER = '7b729e43634697bec851114183001abf402d740a', '8cc6da8da72b6260368c5725b35c78e4ef8b58f9'
PIPELINE = 'source/material_pipeline/material_pipeline.cpp'
TRACKER = 'source/d3d9_texture_tracker.cpp'
SKINNING = 'source/HardwareSkinningHooks.cpp'
TO_PBR = 'source/material_pipeline/to_pbr/to_pbr.cpp'
HOLD = 'nl_rtx_fixes_material_hold_v1'

# The functions source_draws_test.cpp runs as they stand: where each starts and what ends it.
END = '\n}\n'
STRUCT = '\n};\n'
DRAW = 'static HRESULT STDMETHODCALLTYPE Hook_DrawIndexedPrimitive(\n    IDirect3DDevice9* pDevice,'
CUT = [
    (SKINNING, 'struct EyeTexGenDevice {', STRUCT),
    (SKINNING, DRAW + ' D3DPRIMITIVETYPE PrimitiveType,\n', ');\n'),
    (SKINNING, 'struct ModelBoneRemapCache {', STRUCT),
    (SKINNING, 'struct PerStripDrawState {', 'static PerStripDrawState g_PerStripState = {};\n'),
    (SKINNING, 'static bool HardwareSkinningForced() {', END),
    (SKINNING, 'struct AutomaticBlendDeclaration {', STRUCT),
    (SKINNING, 'static AutomaticBlendDeclaration g_automaticBlendDeclarations[16] = {};', 'g_automaticBlendDeclarationCursor = 0;\n'),
    (SKINNING, 'static IDirect3DVertexDeclaration9* AutomaticBlendDeclarationFor(', END),
    (SKINNING, 'static HRESULT DrawAutomaticLargeMeshDIP(', END),
    (SKINNING, 'static __declspec(noinline) HRESULT DrawEyeDIP(', END),
    (SKINNING, DRAW + '\n', END),
    (SKINNING, 'extern "C" __declspec(dllexport) void RTX_SetEyeTexGenState(int enable)', END),
    (SKINNING, 'static void EndEyeTexGen()', END),
    (SKINNING, 'struct AutomaticBonePaletteAccess {', STRUCT),
    (SKINNING, 'static int* DrawAutomaticLargeHardwareMesh(', END),
    ('source/modelload_fixes.cpp', '    bool ShouldKeepLegacyHardwareVtx(', '\n    }\n'),
]
# What the pipeline test compiles of the module, the names that lead to its stand-ins, and two headers of the fixes'
# repository that no patch changes (draw-cost has a copy of what they do).
REAL = [TRACKER, 'source/d3d9_texture_tracker.h', 'source/bind_decision_cache.h', 'source/bind_console_controls.h',
        'source/render_thread_vars.h', 'source/cache_walks.h', 'source/material_hash_lookup.h', 'source/game_root.h',
        'source/game_root_policy.h', 'source/lua_path_policy.h', PIPELINE, 'source/material_pipeline/material_pipeline.h',
        'source/material_pipeline/auto_categorisation/auto_categorisation.cpp',
        'source/material_pipeline/auto_categorisation/auto_categorisation.h',
        'source/material_pipeline/auto_categorisation/player_categories.h']
SDK = ['GarrysMod/FactoryLoader.hpp', 'GarrysMod/Lua/LuaConVars.h', 'filesystem.h', 'icvar.h', 'materialsystem/imaterial.h',
       'materialsystem/imaterialsystem.h', 'materialsystem/imaterialvar.h', 'materialsystem/ishader.h', 'materialsystem/itexture.h',
       'remix/remix.h', 'texture_group_names.h', 'tier0/dbg.h', 'tier1/convar.h']
MODULE = ['material_pipeline/to_pbr/to_pbr.h', 'material_pipeline/shader_fixes/shader_fixes.h',
          'material_pipeline/hash_collision_fixer/hash_collision_fixer.h', 'remixapi/material_lua_bindings.h']
UNCHANGED = ['material_owner_index.h', 'material_pipeline/material_filter.h']
# The tracker alone, in draw-cost's made-up engine.
ALONE = REAL[:7]
SHARED = 'material_pipeline/auto_categorisation/player_categories.h'
UNITS = ['material_hash_lookup_test', 'render_thread_vars_test', 'cache_walks_test', 'eye_texgen_state_test', 'source_draws_test']
# draw-cost's comparison plays Lua that runs while a material is read. Without a material the question whether something is
# a decal reads a file and nothing more. The tracker had asked that a second time for each new picture, and no longer does.
QUESTION = 'bool IsIntrinsicDecalMaterial(const std::string& name, IMaterial*) {\n'
FILE_ALONE = '''bool IsIntrinsicDecalMaterial(const std::string& name, IMaterial* material) {
    if (!material) return name.find("decal") != std::string::npos;
'''
SCRIPT = '''param([string]$Repo, [string]$Root, [string]$Units)
$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $Repo 'tools/lib/VsDevEnv.psm1') -Force
Enter-VsDevEnv | Out-Null
$env:TEMP = $Root
$env:TMP = $Root
$failed = 0
$common = '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/DWIN32_LEAN_AND_MEAN', '/MP'
Set-Location -LiteralPath $Root
foreach ($name in $Units.Split(',')) {
    & cl.exe @common /W4 /WX /UNDEBUG "new\\tests\\$name.cpp" "/Fe$name.exe" "/Fo$name.obj"
    if ($LASTEXITCODE -ne 0) { "FAIL compile $name"; $failed++; continue }
    & (Join-Path $Root "$name.exe")
    if ($LASTEXITCODE -ne 0) { "FAIL run $name"; $failed++ }
}
foreach ($side in 'old', 'new') {
    Set-Location -LiteralPath (Join-Path $Root "$side\\alone")
    & cl.exe @common /O2 /W3 /Isource /Imore /I..\\..\\new\\tests /I..\\..\\new\\tests\\tracker_world\\module `
        /I..\\..\\new\\tests\\tracker_world\\sdk ..\\..\\new\\tests\\tracker_world_test.cpp source\\d3d9_texture_tracker.cpp `
        "/Fealone.exe" /link /INCREMENTAL:NO
    if ($LASTEXITCODE -ne 0) { "FAIL compile the $side tracker"; $failed++ }
}
Set-Location -LiteralPath (Join-Path $Root 'new\\world')
& cl.exe @common /O2 /W3 /wd4099 /Isource /Isdk /I..\\tests /I..\\tests\\sdk "/I$(Join-Path $Repo 'third_party/gmod/include')" `
    ..\\tests\\renderer_change_test.cpp source\\d3d9_texture_tracker.cpp source\\material_pipeline\\material_pipeline.cpp `
    source\\material_pipeline\\auto_categorisation\\auto_categorisation.cpp "/Feworld.exe" /link /INCREMENTAL:NO
if ($LASTEXITCODE -ne 0) { "FAIL compile the pipeline"; $failed++ }
exit $failed
'''


def blob_id(data):
    return hashlib.sha1(b'blob %d\0' % len(data) + data).hexdigest()


def text(path):
    return path.read_bytes().decode('utf-8').replace('\r\n', '\n')


def cut(source, start, end):
    """The one piece of `source` from `start` to the first `end`."""
    if source.count(start) != 1:
        raise AssertionError(f'{source.count(start)} times: {start}')
    at = source.index(start)
    return source[at:source.index(end, at) + len(end)]


def swap(source, old, new):
    """`source` with its one `old` replaced."""
    if source.count(old) != 1:
        raise AssertionError(f'{source.count(old)} times: {old}')
    return source.replace(old, new)


class PatchFiles(unittest.TestCase):
    def test_the_patch_and_its_complete_files(self):
        pins = json.loads((REPO / 'tools/ci/pins.json').read_bytes())['fixes']
        self.assertIn(PATCH.relative_to(REPO).as_posix(), pins['patches'])
        if pins['patches'][-1] == PATCH.relative_to(REPO).as_posix():
            self.assertEqual(pins['patched_tree']['source'], AFTER)
        readme = text(FOLDER / 'README.md')
        for tree in (BEFORE, AFTER):
            self.assertIn(tree, readme)
        self.assertNotIn(b'\r', PATCH.read_bytes())
        patch = PATCH.read_text(encoding='utf-8')
        blocks = re.findall(r'^diff --git a/(\S+) b/\1\n(?:new file mode \d+\n)?index ([0-9a-f]{40})\.\.([0-9a-f]{40})', patch, re.M)
        self.assertEqual(len(blocks), patch.count('diff --git '))
        copies = {p.relative_to(FOLDER).as_posix() for part in ('source', 'tests')
                  for p in (FOLDER / part).rglob('*') if p.is_file()}
        self.assertEqual({name for name, _, _ in blocks}, copies)
        SCRATCH.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='renderer-change-patch-', dir=SCRATCH) as directory:
            root = Path(directory)
            subprocess.run(['git', 'init', '--quiet', root], check=True)
            for part in ('source', 'tests'):
                shutil.copytree(FOLDER / part, root / part)
            for name, _, after in blocks:
                self.assertEqual(blob_id((root / name).read_bytes()), after, name)
            subprocess.run(['git', '-C', root, '-c', 'core.autocrlf=false', 'apply', '--reverse', '--whitespace=nowarn', PATCH],
                           check=True)
            for name, old, _ in blocks:
                left = root / name
                self.assertEqual(blob_id(left.read_bytes()) if left.exists() else '0' * 40, old, name)

    def test_the_worker_hears_that_it_should_end(self):
        """The flag is set with the lock the worker holds while it looks at it. A worker between its look and its sleep
        would miss the call otherwise, and the main thread would wait for it for good: too rare to meet in a test."""
        stop = cut(text(newest(PIPELINE)), 'void Pipeline::StopWorkerThread() {', END)
        self.assertRegex(stop, r'\{\n(?:\s*//.*\n)?\s+std::lock_guard<std::mutex> lock\(m_workerMutex\);\n'
                               r'\s+m_shutdownRequested\.store\(true\);\n\s+\}\n\s+m_workerCondition\.notify_all\(\);')

    def test_nobody_else_asks_the_engine_for_its_materials(self):
        """The hold stops one thread, the pipeline's. The PBR processor's own worker gets what the main thread has read from
        a material (PumpSnapshots, called by the fixes' Lua) and touches none itself."""
        source = text(newest(TO_PBR))
        worker = cut(source, 'void TextureProcessor::WorkerThreadFunc() {', END)
        for word in ('IMaterial', 'materials->', 'FindMaterial', 'FindVar', 'ExtractMaterialPBR'):
            self.assertNotIn(word, worker)
        self.assertEqual(len(re.findall(r'(?<!::)\bExtractMaterialPBR\(|\)\.ExtractMaterialPBR\(', source)), 2)
        self.assertIn('ExtractMaterialPBR(name, job.props)', cut(source, 'void TextureProcessor::PumpSnapshots() {', END))
        for folder in folders():
            for path in (folder / 'source').rglob('*') if (folder / 'source').is_dir() else ():
                if path.suffix in ('.cpp', '.h', '.inl') and 'rtx_water' not in path.parts:
                    self.assertLessEqual(len(re.findall(r'= std::thread\(', text(path))), 1, path)

    def test_what_was_known_by_hash_is_still_answered(self):
        """Lua that has seen a revision of the hashes does not ask again before the next one, and work on a material's maps
        that is under way at the change needs its hashes too."""
        lua = text(newest('source/remixapi/material_lua_bindings.cpp'))
        for name, answers in (('RemixMaterial_GetTextureHash', 'firstValidHash = variants.KnownHashes().front();'),
                              ('RemixMaterial_GetAllTextureHashes', ': variants.KnownHashes()) add(hash);')):
            self.assertIn(answers, cut(lua, f'LUA_FUNCTION({name}) {{', END), name)
        frames = cut(text(newest(TO_PBR)), 'static std::vector<uint64_t> CollectMaterialFrameHashes(', END)
        self.assertIn(': variants.KnownHashes()) {', frames)

    def test_the_skinning_hooks_ask_which_shaders_draw(self):
        source = text(newest(SKINNING))
        asks = cut(source, 'bool HardwareSkinning_DrawnByPrograms() {', END)
        # The engine guard answers under this name, by the shaders that are selected (engine_guard/material_mode.cpp).
        self.assertIn('"MaterialSystemHardwareConfig012"', asks)
        self.assertIn('SupportsVertexAndPixelShaders()', asks)
        guard = text(REPO / 'engine_guard/material_mode.cpp')
        self.assertIn('"MaterialSystemHardwareConfig012"', guard)
        # r_forcehwskin counts in one place. The other reads are a line of the diagnostics.
        diagnostics = source.index('[HWSkin] Eye draw route')
        reads = [m.start() for m in re.finditer(r'r_forcehwskin->GetBool\(\)', source)]
        self.assertEqual(len(reads), 2)
        self.assertIn('r_forcehwskin->GetBool()', cut(source, 'static bool HardwareSkinningForced() {', END))
        self.assertTrue(diagnostics < reads[1] < diagnostics + 1500)
        for hook in ('Define_method_Hook(void*, R_StudioCreateSingleMesh, void*,', 'Define_method_Hook(int, R_StudioDrawEyeball, void*,',
                     'int* HardwareSkinning_DrawDynamicMesh(', 'Define_method_Hook(__int64, R_StudioDrawGroupHWSkin, void*,'):
            self.assertIn('HardwareSkinningForced()', cut(source, hook, END), hook)
        static = cut(source, 'Define_method_Hook(__int64, R_StudioDrawGroupHWSkin, void*,', END)
        self.assertRegex(static, r'automaticLargeMesh = g_automaticLargeMeshGroup == pGroup && pGroup != nullptr &&\s+'
                                 r'!HardwareSkinning_DrawnByPrograms\(\);')
        # What an eye needs is on the device for its own draw alone (source_draws_test.cpp). Nothing else here sets a sampler or
        # a texture stage behind Source's shader API, and the net is under every eye and before every static group.
        device = cut(source, 'struct EyeTexGenDevice {', STRUCT)
        for call in ('->SetSamplerState(', '->SetTextureStageState('):
            self.assertEqual((source.count(call), device.count(call)), (1, 1), call)
        self.assertEqual(source.count('    EndEyeTexGen();'), 3)

    def test_the_light_of_sources_models_is_sources(self):
        """r_forcehwlight is path tracing's as well. Where a model's lighting is chosen Source's result goes on as it is, and it
        has to reach the model's dynamic meshes too."""
        source = text(newest('source/prop_fixes.cpp'))
        setup = cut(source, 'Define_method_Hook(IMaterial*, R_StudioSetupSkinAndLighting, void*,', END)
        self.assertLess(setup.index('if (SourceLightingActive()) {'), setup.index('r_forcehwlight->GetBool()'))
        mesh = cut(source, 'Define_method_Hook(int*, R_StudioDrawDynamicMesh, void*,', END)
        self.assertEqual(mesh.count('r_forcehwlight->GetBool()'), 1)
        self.assertIn('r_forcehwlight->GetBool() && !SourceLightingActive()) {', mesh)


@unittest.skipUnless(os.name == 'nt' and VS.is_dir(), 'MSVC x64 Build Tools unavailable')
class Regressions(unittest.TestCase):
    """The sources as the patches leave them, with this one (new) and without it (old)."""

    @classmethod
    def setUpClass(cls):
        SCRATCH.mkdir(parents=True, exist_ok=True)
        cls.directory = tempfile.TemporaryDirectory(prefix='renderer-change-', dir=SCRATCH)
        cls.root = Path(cls.directory.name)
        order = folders()
        at = order.index(FOLDER)
        for side, part_of in (('old', order[:at]), ('new', order[:at + 1])):
            tree = cls.root / side
            for folder in part_of:
                for part in ('source', 'tests'):
                    if (folder / part).is_dir():
                        shutil.copytree(folder / part, tree / part, dirs_exist_ok=True)
            cls.copy(tree, tree / 'alone', [name for name in ALONE if (tree / name).is_file()])
            cls.copy(tree / 'source', tree / 'alone/more', [SHARED])
        new = cls.root / 'new'
        cls.copy(new, new / 'world', REAL)
        cls.copy(new / 'tests/tracker_world/module', new / 'world/source', UNCHANGED)
        for names, root, stand_in in ((SDK, 'sdk', 'engine.h'), (MODULE, 'source', 'module.h')):
            for name in names:
                path = new / 'world' / root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(f'#pragma once\n#include "renderer_change/{stand_in}"\n', encoding='utf-8')
        (new / 'tests/hooks.inl').write_text('\n'.join(cut(text(new / name), start, end) for name, start, end in CUT), encoding='utf-8')
        world = new / 'tests/tracker_world_test.cpp'
        world.write_text(swap(text(world), QUESTION, FILE_ALONE), encoding='utf-8')
        script = cls.root / 'run.ps1'
        script.write_text(SCRIPT, encoding='utf-8')
        cls.result = subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', str(script), '-Repo',
                                     str(REPO), '-Root', str(cls.root), '-Units', ','.join(UNITS)],
                                    capture_output=True, text=True, timeout=900)

    @staticmethod
    def copy(source, target, names):
        for name in names:
            (target / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source / name, target / name)

    @classmethod
    def tearDownClass(cls):
        cls.directory.cleanup()

    def setUp(self):
        self.assertEqual(self.result.returncode, 0, self.result.stdout + self.result.stderr)

    def run_all(self, program, runs):
        """Several runs at once: most of their time is waiting. In the order of `runs`: code and output."""
        def one(options):
            done = subprocess.run([str(self.root / program), *map(str, options)], capture_output=True, text=True, timeout=300)
            return done.returncode, done.stdout.strip()
        with ThreadPoolExecutor(4) as pool:
            return list(pool.map(one, runs))

    def test_the_units_pass(self):
        for line in ('PASS: ownership invariants', 'PASS render-thread vars:', 'PASS cache walks:', 'PASS eye texgen:',
                     'PASS source draws'):
            self.assertIn(line, self.result.stdout)

    def test_a_change_of_the_renderer(self):
        """Worker, tracker, pipeline and categoriser as they are built, a made-up engine around them."""
        scenes = ('limit', 'values', 'changes', 'kept', 'mixed', 'late', 'race', 'wait', 'unload', 'storm')
        runs = [(scene, *thread) for scene in scenes for thread in ([], ['--render']) if scene != 'limit' or thread]
        for run, (code, said) in zip(runs, self.run_all('new/world/world.exe', runs)):
            with self.subTest(run=run):
                self.assertEqual((code, said), (0, f'PASS {run[0]}, drawn on the {"render" if len(run) > 1 else "main"} thread'))

    def test_without_the_hold_the_worker_meets_the_reload(self):
        """The crash, as far as it goes here: the made-up engine counts who asks it during its reload."""
        [(code, said)] = self.run_all('new/world/world.exe', [('race', '--without-hold')])
        self.assertEqual(code, 1, said)
        self.assertRegex(said, r"^FAIL a worker's questions during the reload: [1-9]\d*$")

    def test_nothing_is_different_while_the_renderer_stays(self):
        """The tracker before this patch and with it, over draw-cost's histories: what they do and what they hold. The one
        difference, a second look into the same file, is silent there (QUESTION)."""
        runs = [('--seed', seed, '--draws', 20000, *thread) for seed in range(1, 9) for thread in ([], ['--render'])]
        for run, old, new in zip(runs, self.run_all('old/alone/alone.exe', runs), self.run_all('new/alone/alone.exe', runs)):
            with self.subTest(run=run):
                self.assertEqual(old[0], 0, old)
                self.assertEqual(old, new)
                self.assertRegex(new[1], r'^trace [0-9a-f]{16} [1-9]\d{3,} end [0-9a-f]{16} [1-9]\d+ ')


if __name__ == '__main__':
    unittest.main()
