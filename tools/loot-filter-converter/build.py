"""Build the optional portable converter; keep all output outside source."""
from pathlib import Path
from importlib.metadata import distribution
import argparse
import hashlib
import json
import shutil
import subprocess
import sys
import zipfile

root = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--output-dir', type=Path, default=root.parents[1].parent/'build-loot-filter-converter')
parser.add_argument('--refresh-bundled-exe', action='store_true', help='Update the ready-to-run artifact beside the source after a successful build.')
args = parser.parse_args()
build = args.output_dir.resolve()
if build.is_relative_to(root.parents[1]):
    parser.error('Choose an output directory outside the plugin source tree.')
build.mkdir(parents=True, exist_ok=True)
pyi = distribution('pyinstaller')
if pyi.version != '6.19.0':
    raise RuntimeError('Install requirements-build.txt for the documented PyInstaller toolchain.')
command = [sys.executable, '-m', 'PyInstaller', '--noconfirm', '--clean', '--onefile',
           '--console', '--noupx', '--name', 'LootFilterConverter', '--icon', 'NONE',
           '--version-file', str(root/'version_info.txt'), '--distpath', str(build/'dist'),
           '--workpath', str(build/'work'), '--specpath', str(build),
           '--paths', str(root/'src'), str(root/'src/main.py')]
subprocess.run(command, cwd=root, check=True)
exe = build/'dist/LootFilterConverter.exe'
package = build/'portable'
package.mkdir(exist_ok=True)
shutil.copy2(exe, package/exe.name)
for name in ['README.md', 'LICENSE', 'THIRD_PARTY_NOTICES.md', 'LICENSE-Python.txt', 'LICENSE-PyInstaller.txt']:
    shutil.copy2(root/name, package/name)
sha = hashlib.sha256(exe.read_bytes()).hexdigest()
(package/'SHA256.txt').write_text(sha+'  '+exe.name+'\n', encoding='ascii')
info = dict(version='1.0.0', author='MadMike', python='3.13 x64', pyinstaller=pyi.version,
            executable_sha256=sha, application_sources={p.relative_to(root).as_posix():
            hashlib.sha256(p.read_bytes()).hexdigest() for p in (root/'src').glob('*.py')})
(package/'BUILD_INFO.json').write_text(json.dumps(info,indent=2),encoding='utf-8')
if args.refresh_bundled_exe:
    for name in ['LootFilterConverter.exe','SHA256.txt','BUILD_INFO.json']:
        shutil.copy2(package/name,root/name)
archive = build/'LootFilterConverter-1.0.0-win64.zip'
with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as out:
    for path in sorted(package.iterdir()):
        out.write(path, path.name)
(build/'build-verification.json').write_text(json.dumps(dict(
    version='1.0.0', author='MadMike', configuration='optimized portable application',
    sha256=sha, pyinstaller=pyi.version, python=sys.version, executable=str(exe), archive=str(archive)), indent=2))
print('Built:', exe, flush=True)
print('SHA-256:', sha, flush=True)
