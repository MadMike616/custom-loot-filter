"""Folder-local Lua filter conversion. Copyright (c) 2026 MadMike. MIT."""
from pathlib import Path
import hashlib
import json
import os
import re
import stat
import tomllib
from literal_lua import Reader, LuaDataError
import engine

VERSION = '1.0.0'
MAX_OUTPUT = 64 * 1024

def read_filter(path):
    info=path.lstat()
    if not stat.S_ISREG(info.st_mode) or path.is_symlink() or getattr(info,'st_file_attributes',0)&0x400:
        raise ValueError('Only regular Lua files in this folder are supported; links are not followed.')
    if path.stat().st_size > 16 * 1024 * 1024:
        raise LuaDataError('File exceeds the 16 MiB input limit.')
    raw = path.read_bytes()
    text = raw.decode('utf-8-sig')
    reader = Reader(text)
    data, rules = reader.root()
    return raw, text, reader, data, rules

def scan_folder(folder):
    compatible, ignored = [], []
    for path in sorted(folder.iterdir(), key=lambda p: p.name.casefold()):
        if path.suffix.casefold() != '.lua':
            continue
        try:
            info = path.lstat()
            if not stat.S_ISREG(info.st_mode) or path.is_symlink() or getattr(info, 'st_file_attributes', 0) & 0x400:
                continue
            parsed = read_filter(path)
            compatible.append((path, len(parsed[-1])))
        except (OSError, ValueError, RecursionError) as error:
            ignored.append((path.name, str(error)))
    return compatible, ignored

def validate_source_rule(rule):
    for name in ['ethereal', 'runeword', 'hide', 'enabled']:
        if name in rule and not isinstance(rule[name], bool):
            raise ValueError(f'{name} must be true or false.')
    if 'itype' in rule:
        values=rule['itype'] if isinstance(rule['itype'],list) else [rule['itype']]
        if not values or any(not ((type(value) is int and 0<=value<=2147483647) or (isinstance(value,str) and value)) for value in values):
            raise ValueError('Item types must be nonempty names/codes or nonnegative numeric IDs.')
    for name in ['quality','sockets']:
        if name in rule:
            values=rule[name] if isinstance(rule[name],list) else [rule[name]]
            if not values or any(isinstance(value,bool) or not isinstance(value,(int,str)) for value in values):
                raise ValueError(f'{name} must contain numeric selectors.')
    for name, maximum in [('rarity', 2), ('index', 2147483647)]:
        if name in rule:
            values = rule[name] if isinstance(rule[name], list) else [rule[name]]
            if not values or any(type(value) is not int or not 0 <= value <= maximum for value in values):
                raise ValueError(f'{name} must contain integers from 0 to {maximum}.')
    stats = rule.get('stat', [])
    stats = stats if isinstance(stats, list) else [stats]
    for check in stats:
        if not isinstance(check, dict) or type(check.get('index')) is not int or not 0 <= check['index'] < 32768:
            raise ValueError('Stat indexes must be numeric IDs from 0 to 32767.')
        if type(check.get('value')) is not int or not -2147483648 <= check['value'] <= 2147483647:
            raise ValueError('Stat values must be signed 32-bit integers.')
        if 'param' in check:
            params = check['param'] if isinstance(check['param'], list) else [check['param']]
            if not params or any(type(value) is not int or not 0 <= value <= 65535 for value in params):
                raise ValueError('Stat parameters must be integers from 0 to 65535.')

def validate_output_rule(lines):
    try:
        data = tomllib.loads('[[custom-loot-filter.rules]]\n' + '\n'.join(lines))['custom-loot-filter']['rules'][0]
    except tomllib.TOMLDecodeError as error:
        raise ValueError(f'Cannot represent this rule as valid TOML (possibly repeated stat checks): {error}') from error
    for key, maximum in [('notify', 240), ('label', 127)]:
        if key in data:
            text = data[key]
            if len(text.encode('utf-8')) > maximum or any(ord(ch) < 32 for ch in text):
                raise ValueError(f'{key} exceeds its {maximum}-byte limit or contains control characters.')
    return data

def convert_document(path):
    raw, text, reader, data, rules = read_filter(path)
    spans = {id(value): (start, end) for start, end, value in reader.tables}
    sections, records = [], []
    for number, rule in enumerate(rules, 1):
        start, end = spans[id(rule)]
        title = str(rule.get('label', f'Rule {number}')).replace('\r', ' ').replace('\n', ' ')
        lines, blocked, notes = [], [], []
        try:
            validate_source_rule(rule)
            lines, blocked, notes = engine.convert(rule, number)
            if not blocked:
                validate_output_rule(lines)
        except (ValueError, TypeError, KeyError, IndexError, AttributeError, OverflowError) as error:
            blocked.append(str(error) or 'Unsupported rule value.')
        duplicates = [(text.count('\n', 0, pos) + 1, key) for pos, key in reader.duplicates if start <= pos < end]
        for line, key in duplicates:
            notes.append(f'Duplicate field {key!r} on source line {line}: the last value wins, as in Lua.')
        status = 'Inactive' if blocked else 'Converted'
        record = dict(number=number, title=title, line=text.count('\n', 0, start) + 1,
                      status=status, reasons=blocked, notes=notes, original=text[start:end])
        records.append(record)
        section = f'# Rule {number:03}. {title}\n# Source line {record["line"]}.\n'
        if blocked:
            section += '# INACTIVE - see the conversion report.\n'
            section += '\n'.join('# ' + line for line in record['original'].splitlines())
        else:
            section += '[[custom-loot-filter.rules]]\n' + '\n'.join(lines)
        sections.append(section)
    output = '# Converted by Loot Filter Converter ' + VERSION + ' (MadMike)\n'
    output += '# Source: ' + path.name.replace('\n', ' ') + '\n'
    output += '# Read the accompanying report before using this filter.\n[custom-loot-filter]\n\n'
    output += '\n\n'.join(sections) + '\n'
    active = sum(x['status'] == 'Converted' for x in records)
    parsed = tomllib.loads(output)['custom-loot-filter'].get('rules', [])
    if len(parsed) != active:
        raise ValueError('Internal rule-count validation failed; no output was written.')
    if len(output.encode('utf-8')) > MAX_OUTPUT:
        raise ValueError('Converted output exceeds the plugin’s 64 KiB filter limit. Split the source filter into smaller files.')
    report = [f'Loot Filter Converter {VERSION} - conversion report',
              f'Source: {path.name}', f'Source SHA-256: {hashlib.sha256(raw).hexdigest()}',
              f'Source rules: {len(rules)}; active: {active}; inactive: {len(rules)-active}.', '',
              'Lua was read as data and was never executed.',
              'Unsupported conditions keep the entire rule inactive. Original tables are retained below.',
              'Rules use the first match for each action independently. Lua can accumulate decorations and later overrides;',
              'those combinations cannot always be reproduced. Review overlapping rules and their order.',
              'Chat applies to fresh drops. Inventory/vendor-only actions, audio, live Grail/identified conditions,',
              'filter levels, override files and unsupported appearance effects are not available in the target plugin.',
              'Numeric stats and layers are preserved. Verify IDs and item codes against the mod’s own tables.', '']
    if isinstance(data, dict):
        settings = sorted(str(key) for key in data if key != 'rules')
        if settings:
            report += ['Source-level settings (not transferred): ' + ', '.join(settings), '']
    for record in records:
        report.append(f'Rule {record["number"]:03}: {record["title"]} - {record["status"]} (line {record["line"]})')
        report += ['  ' + note for note in record['reasons'] + record['notes']]
        if record['status'] == 'Inactive':
            report += ['Original Lua:', record['original']]
        report.append('')
    audit = dict(version=VERSION, source=path.name, source_sha256=hashlib.sha256(raw).hexdigest(),
                 source_rules=len(rules), active_rules=active, inactive_rules=len(rules)-active, rules=records)
    return output, '\n'.join(report) + '\n', audit

def write_conversion(source):
    output, report, audit = convert_document(source)
    stem = source.stem
    suffix = 1
    while True:
        name = stem if suffix == 1 else f'{stem}-converted-{suffix}'
        paths = [source.with_name(name + extension) for extension in ['.toml', '-conversion-report.txt', '.audit.json']]
        if not any(path.exists() for path in paths):
            break
        suffix += 1
    payloads = [output, report, json.dumps(audit, ensure_ascii=False, indent=2) + '\n']
    created = []
    try:
        for path, payload in zip(paths, payloads):
            with path.open('x', encoding='utf-8', newline='\n') as stream:
                created.append(path)
                stream.write(payload)
    except BaseException:
        for path in created:
            path.unlink(missing_ok=True)
        raise
    return paths, audit
