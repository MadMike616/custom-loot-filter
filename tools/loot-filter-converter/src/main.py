"""Portable numbered-menu application. Copyright (c) 2026 MadMike. MIT."""
from pathlib import Path
import argparse
import sys
from converter import VERSION, scan_folder, write_conversion

def application_folder():
    return Path(sys.executable).resolve().parent if getattr(sys, 'frozen', False) else Path(__file__).resolve().parent.parent

def main():
    parser = argparse.ArgumentParser(description='Convert literal D2RHUD Lua filters beside this executable to Custom Loot Filter TOML.')
    parser.add_argument('--version', action='version', version=VERSION)
    parser.add_argument('--no-pause', action='store_true', help=argparse.SUPPRESS)
    args = parser.parse_args()
    if hasattr(sys.stdout, 'reconfigure'):
        sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    status = 0
    try:
        folder = application_folder()
        print(f'Loot Filter Converter {VERSION} by MadMike\n')
        print(f'Folder: {folder}\nOnly this folder is scanned; subfolders are ignored.\n')
        filters, ignored = scan_folder(folder)
        if not filters:
            print('No compatible .lua filters found. Place a literal D2RHUD filter beside this executable.')
        else:
            print('Compatible filters:')
            for number, (path, count) in enumerate(filters, 1):
                print(f'  {number}. {path.name} ({count} rules)')
            print('  0. Exit\n')
            while True:
                answer = input('Which filter should be converted? ').strip()
                if answer.casefold() in ('0', 'q', 'quit'):
                    return 0
                if answer.isascii() and answer.isdigit() and 1 <= int(answer) <= len(filters):
                    selected = filters[int(answer) - 1][0]
                    break
                print(f'Enter a number from 1 to {len(filters)}, or 0 to exit.')
            paths, audit = write_conversion(selected)
            print(f'\nConverted {audit["active_rules"]} rules; {audit["inactive_rules"]} remain inactive with explanations.')
            for path in paths:
                print('Saved: ' + path.name)
            print('\nRead the conversion report before importing the TOML. The source and existing outputs are unchanged.')
        if ignored:
            print('\nOther .lua files were not compatible:')
            for name, reason in ignored:
                print(f'  {name}: {reason}')
    except (OSError, ValueError, RecursionError) as error:
        print('\nConversion failed: ' + str(error))
        status = 1
    except (EOFError, KeyboardInterrupt):
        print('\nCancelled.')
        status = 1
    if not args.no_pause:
        try:
            input('\nPress Enter to close...')
        except (EOFError, KeyboardInterrupt):
            pass
    return status

if __name__ == '__main__':
    raise SystemExit(main())
