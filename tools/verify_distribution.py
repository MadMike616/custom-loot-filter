"""Verify that public source/release archives contain only approved filters."""
from pathlib import Path, PurePosixPath
import argparse
import hashlib
import json
import zipfile

PUBLIC_FILTERS = frozenset({
    '01 Balanced Highlights.toml', '02 Leveling Companion.toml',
    '03 Runeword Workshop.toml', '04 Grail Collector.toml', '05 Quiet Endgame.toml',
})
PRESET_DIR = 'examples/premade-filters/'
SETTINGS = 'config/custom-loot-filter.toml'

def verify_source(root):
    filters = {p.relative_to(root).as_posix() for p in root.rglob('*.toml')}
    expected = {PRESET_DIR+name for name in PUBLIC_FILTERS} | {SETTINGS}
    if filters != expected:
        raise ValueError(f'Unexpected/missing source TOMLs: {filters ^ expected}')
    if {p.name for p in (root/PRESET_DIR).iterdir()} != PUBLIC_FILTERS | {'FILTERS.md'}:
        raise ValueError('The public preset folder must contain only five filters and FILTERS.md.')
    tool=root/'tools/loot-filter-converter'
    info=json.loads((tool/'BUILD_INFO.json').read_text('utf-8'))
    digest=hashlib.sha256((tool/'LootFilterConverter.exe').read_bytes()).hexdigest()
    if digest!=info['executable_sha256'] or (tool/'SHA256.txt').read_text('ascii').split()[0]!=digest:
        raise ValueError('Companion executable checksum differs from its verified build.')
    for name,value in info['application_sources'].items():
        if hashlib.sha256((tool/name).read_bytes()).hexdigest()!=value:
            raise ValueError('Companion source changed since its bundled EXE was built: '+name)
    if list(root.rglob('*.lua')):
        raise ValueError('Private source Lua filters must not be uploaded.')

def verify_archive(path):
    with zipfile.ZipFile(path) as archive:
        names = {name for name in archive.namelist() if not name.endswith('/')}
        if any(PurePosixPath(n).is_absolute() or '..' in PurePosixPath(n).parts or ':' in n for n in names):
            raise ValueError('Unsafe archive path.')
        tomls = {n for n in names if n.casefold().endswith('.toml')}
        source = 'CMakeLists.txt' in names
        prefix = PRESET_DIR if source else 'd2rloader/config/Loot Filters/'
        expected = {prefix+name for name in PUBLIC_FILTERS}
        if source:
            expected.add(SETTINGS)
        if tomls != expected or any(n.casefold().endswith('.lua') for n in names):
            raise ValueError(f'Nonpublic/missing filter in archive: {tomls ^ expected}')
        for n in tomls:
            if n != SETTINGS and b'filter_migration_complete' in archive.read(n):
                raise ValueError('Completion token in a distributed filter.')
        if source:
            tool='tools/loot-filter-converter/'
            info=json.loads(archive.read(tool+'BUILD_INFO.json'))
            if hashlib.sha256(archive.read(tool+'LootFilterConverter.exe')).hexdigest()!=info['executable_sha256']:
                raise ValueError('Source bundle companion executable hash differs.')
            for name,digest in info['application_sources'].items():
                if hashlib.sha256(archive.read(tool+name)).hexdigest()!=digest:
                    raise ValueError('Source bundle companion source hash differs: '+name)
        if not source:
            tool = 'd2rloader/plugins/custom-loot-filter/tools/loot-filter-converter/'
            required = {'LootFilterConverter.exe','README.md','LICENSE','THIRD_PARTY_NOTICES.md',
                        'LICENSE-Python.txt','LICENSE-PyInstaller.txt','SHA256.txt'}
            if not {tool+n for n in required} <= names:
                raise ValueError('Missing companion converter executable or required notices.')

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument('--archive', type=Path, action='append', default=[])
    args = parser.parse_args()
    verify_source(args.source)
    for archive in args.archive:
        verify_archive(archive)
    print('Verified: five public gameplay filters; private profiles excluded.')
