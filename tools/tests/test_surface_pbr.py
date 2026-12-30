"""The surface converter (ADR 0672): the patch is the last one the module is built with, and its own C++ test passes, with the
shipped network's weights."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from test_endfield_maps import REPO, SKINNING, text
from test_queued_draws import added

PATCH = SKINNING / 'surface-pbr/surface-pbr.patch'
FOLDER = 'source/material_pipeline/to_pbr'
NEW = [f'{FOLDER}/surface_{name}' for name in ('class.h', 'converter.cpp', 'converter.h', 'dds.h', 'image.h', 'maps.h', 'net.cpp', 'net.h', 'vmt.h')]
WEIGHTS = REPO / 'packages/fixes/garrysmod/garrysmod/addons/remixbinary/data_static/rtx_surface_net.dat'
VS = Path(os.environ.get('ProgramFiles(x86)', 'C:/Program Files (x86)')) / 'Microsoft Visual Studio/2022/BuildTools'
SCRIPT = '''param([string]$Repo, [string]$Scratch, [string]$Weights)
$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $Repo 'tools/lib/VsDevEnv.psm1') -Force
Enter-VsDevEnv | Out-Null
$env:TEMP = $Scratch
$env:TMP = $Scratch
Set-Location -LiteralPath $Scratch
$folder = 'source/material_pipeline/to_pbr'
& cl.exe /nologo /MP2 /O1 /EHsc /std:c++17 /W4 /WX /UNDEBUG /DWIN32_LEAN_AND_MEAN /DNOMINMAX /utf-8 tests/surface_pbr_test.cpp "$folder/surface_converter.cpp" "$folder/surface_net.cpp" /Fe:surface_pbr_test.exe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& (Join-Path $Scratch 'surface_pbr_test.exe') (Join-Path $Scratch 'files') $Weights
exit $LASTEXITCODE
'''


class SurfacePbrTests(unittest.TestCase):
    def test_the_module_is_built_with_it(self):
        patches = json.loads((REPO / 'tools/ci/pins.json').read_text(encoding='utf-8'))['fixes']['patches']
        self.assertIn(PATCH.relative_to(REPO).as_posix(), patches)

    @unittest.skipUnless(VS.is_dir(), 'the C++ build tools are not installed')
    def test_the_converter(self):
        """Hashes, names, material files, nothing claimed without evidence, reuse, limits, broken files, the network."""
        patch = PATCH.read_text(encoding='utf-8')
        scratch = REPO / 'out/tmp'
        scratch.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=scratch) as folder:
            root = Path(folder)
            for path in [*NEW, 'tests/surface_pbr_test.cpp']:
                (root / path).parent.mkdir(parents=True, exist_ok=True)
                (root / path).write_text('\n'.join(added(patch, path)) + '\n', encoding='utf-8', newline='\n')
            codec = SKINNING / 'autopbr' / FOLDER / 'dds_codec.h'
            (root / FOLDER / 'dds_codec.h').write_text(text(codec), encoding='utf-8', newline='\n')
            weights = root / 'weights.dat'
            packed = WEIGHTS.with_name(WEIGHTS.name + '.xz')
            if packed.is_file() and packed.stat().st_size > 1024:  # not a Git LFS pointer
                import lzma
                weights.write_bytes(lzma.decompress(packed.read_bytes()))
            script = root / 'run.ps1'
            script.write_text(SCRIPT, encoding='utf-8')
            result = subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', str(script), '-Repo', str(REPO),
                                     '-Scratch', folder, '-Weights', str(weights)], capture_output=True, text=True, timeout=240)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('all checks passed', result.stdout)
            if weights.is_file():
                self.assertIn('against the trainer', result.stdout)


if __name__ == '__main__':
    unittest.main()
