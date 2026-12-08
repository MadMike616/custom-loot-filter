"""Create a public source ZIP without build output, user filters or QA profiles."""
from pathlib import Path
import argparse
import zipfile
from verify_distribution import verify_source, verify_archive

ROOT_FILES = {'AGENTS.md','CMakeLists.txt','README.md','FILTER_SETUP.md','SKILL_EFFECTS.md',
              'SCREENSHOTS.md','CHANGELOG.md','HOOK_INVENTORY.md','HOOK_INVENTORY_TEMPLATE.md','LICENSE',
              'THIRD_PARTY_NOTICES.md','.gitignore','.gitattributes','COMPATIBILITY.md','RELEASE_NOTES.md','SDK-0.5.0-LICENSE'}
ROOT_DIRS = {'src','resources','cmake','config','examples','tools','docs'}

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    output = args.output.resolve()
    if output.is_relative_to(root):
        parser.error('Write the archive outside the source tree.')
    verify_source(root)
    files = []
    for path in sorted(root.rglob('*')):
        relative = path.relative_to(root)
        if not path.is_file() or '.git' in relative.parts or '__pycache__' in relative.parts or path.suffix in {'.pyc','.pyo'}:
            continue
        if relative.parts[0] not in ROOT_DIRS and relative.as_posix() not in ROOT_FILES:
            raise ValueError('Unexpected public source file: '+relative.as_posix())
        if path.suffix.casefold() in {'.exe','.dll','.obj','.pdb','.lib','.lua','.zip'} and relative.as_posix() != 'tools/loot-filter-converter/LootFilterConverter.exe':
            raise ValueError('Build output/private input in source: '+relative.as_posix())
        files.append((path,relative.as_posix()))
    output.parent.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(output,'w',zipfile.ZIP_DEFLATED) as archive:
        for path,relative in files:
            archive.write(path,relative)
    verify_archive(output)
    print(f'Wrote {len(files)} source files: {output}')
