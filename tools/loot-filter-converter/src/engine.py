"""D2RHUD literal-rule conversion; never executes source Lua.

Copyright (c) 2026 MadMike. MIT License.
Maintained as the optional Custom Loot Filter companion converter.
"""
import json
import re
quote = lambda value: json.dumps(value, ensure_ascii=False)
array = lambda values: '[' + ', '.join(quote(value) for value in values) + ']'
quality_names = ['', 'inferior', 'normal', 'superior', 'magic', 'set', 'rare', 'unique', 'crafted']
towns = ['Rogue Encampment', 'Lut Gholein', 'Kurast Docktown', 'The Pandemonium Fortress', 'Harrogath']
colors = {'gold': (199, 179, 120), 'white': (255, 255, 255), 'red': (242, 46, 43), 'green': (28, 209, 3), 'blue': (89, 128, 255), 'gray': (140, 140, 140), 'orange': (255, 128, 0), 'yellow': (255, 255, 99), 'purple': (191, 89, 240)}
tag = re.compile('\\{([A-Za-z ]+)\\}')
all_color_names = set(colors) | {'pink', 'turquoise', 'lilac', 'dark green', 'black', 'tan', 'grey'}
allowed = {'label', 'code', 'codes', 'quality', 'sockets', 'ethereal', 'stat', 'pstat', 'area', 'location', 'hide', 'notify', 'border', 'prefix', 'suffix', 'name_override', 'background', 'name_style', 'prefix_desc', 'suffix_desc', 'enabled', 'itype', 'rarity', 'identified', 'runeword', 'index', 'filter_levels', 'grail'}

def numeric(value):
    if isinstance(value, int):
        return ('==', value)
    value = value.strip()
    match = re.fullmatch('(>=|<=|==|!=|>|<)?\\s*(\\d+)([+-]?)', value)
    if not match:
        raise ValueError(f'Unsupported numeric selector: {value!r}')
    op, count, suffix = match.groups()
    if not not (op and suffix):
        raise ValueError('Unsupported or malformed rule value.')
    return (op or {'+': '>=', '-': '<=', '': '=='}[suffix], int(count))

def matches(actual, op, count):
    return {'==': actual == count, '!=': actual != count, '>=': actual >= count, '<=': actual <= count, '>': actual > count, '<': actual < count}[op]

def comparison(check):
    if not set(check) <= {'index', 'op', 'value', 'param'}:
        raise ValueError('Unsupported or malformed rule value.')
    if not check['op'] in ('>=', '<=', '==', '!=', '>', '<'):
        raise ValueError('Unsupported or malformed rule value.')
    if not isinstance(check['value'], int):
        raise ValueError('Unsupported or malformed rule value.')
    return quote(f"{check['op']} {check['value']}")

def normalize_text(text, notes):
    if '\n' in text or '\r' in text:
        text = re.sub('\\s*[\\r\\n]+\\s*', ' ', text)
        notes.append('Multiline label flattened to one line; native templates do not accept newline escapes.')
    text = text.replace('{name}', '{item}')

    def normalize(match):
        name = match[1]
        if name == 'item':
            return match[0]
        name = name.lower().replace('grey', 'gray')
        if name not in colors and name != 'pink':
            raise ValueError(f'Unsupported label placeholder/color: {match[0]}')
        return '{' + name + '}'
    text = tag.sub(normalize, text)
    return re.sub('(\\{[^{}]+\\})\\[', '[\\1', text)

def convert(rule, number):
    unknown = set(rule) - allowed
    if unknown:
        return ([], ['Unsupported fields: ' + ', '.join(sorted(unknown))], [])
    blocked, notes, lines = ([], [], [])
    if rule.get('enabled') is False:
        blocked.append('Disabled in the original Lua (enabled = false).')
    for key in ('identified', 'grail', 'filter_levels'):
        if key in rule:
            blocked.append(f'Unsupported condition `{key} = {json.dumps(rule[key], ensure_ascii=False)}`.')
    codes = rule.get('codes', rule.get('code'))
    if isinstance(codes, dict):
        if not set(codes) == {'NOT'}:
            raise ValueError('Unsupported or malformed rule value.')
        excluded = codes['NOT']
        if not (isinstance(excluded, list) and excluded):
            raise ValueError('Unsupported or malformed rule value.')
        if not all((0 < len(code) <= 4 and all((33 <= ord(ch) <= 126 for ch in code)) for code in excluded)):
            raise ValueError('Unsupported or malformed rule value.')
        lines.append('exclude_codes = ' + array(excluded))
    elif codes and codes != 'allitems':
        codes = codes if isinstance(codes, list) else [codes]
        if not all((0 < len(code) <= 4 and all((33 <= ord(ch) <= 126 for ch in code)) for code in codes)):
            raise ValueError('Unsupported or malformed rule value.')
        lines.append('codes = ' + array(codes))
    if 'itype' in rule:
        types = rule['itype']
        if not (isinstance(types, (int, str, list)) and types):
            raise ValueError('Unsupported or malformed rule value.')
        lines.append('itype = ' + (array(types) if isinstance(types, list) else quote(types)))
    for key in ('rarity', 'index'):
        if key in rule:
            lines.append(key + ' = ' + (array(rule[key]) if isinstance(rule[key], list) else str(rule[key])))
    if 'location' in rule:
        locations = rule['location'] if isinstance(rule['location'], list) else [rule['location']]
        if 'onground' not in locations:
            blocked.append('Original applies only in inventory/equipment/vendor views; no ground action applies.')
        elif locations != ['onground']:
            notes.append('Only the ground-label portion is converted; inventory, equipment, and vendor displays are not changed.')
    if 'quality' in rule:
        source = rule['quality'] if isinstance(rule['quality'], list) else [rule['quality']]
        selected = [name for i, name in enumerate(quality_names) if i and any((matches(i, *numeric(value)) for value in source))]
        if not selected:
            raise ValueError('Unsupported or malformed rule value.')
        lines.append('qualities = ' + array(selected))
    if 'sockets' in rule:
        value = rule['sockets']
        if isinstance(value, list) or (isinstance(value, str) and ',' in value):
            values = value if isinstance(value, list) else value.split(',')
            lines.append('sockets = ' + array([int(value) for value in values]))
        else:
            op, count = numeric(value)
            if op in ('==', '<=', '<'):
                values = [count] if op == '==' else list(range(count + (op == '<=')))
                if not values:
                    raise ValueError('Unsupported or malformed rule value.')
                lines.append('sockets = ' + array(values))
            else:
                lines.append('property.sock = ' + quote(f'{op} {count}'))
    if 'ethereal' in rule:
        lines.append('ethereal = ' + str(rule['ethereal']).lower())
    if 'runeword' in rule:
        if not isinstance(rule['runeword'], bool):
            raise ValueError('Unsupported or malformed rule value.')
        lines.append('runeword = ' + str(rule['runeword']).lower())
    if 'pstat' in rule:
        if rule['pstat']['index'] != 12 or 'param' in rule['pstat']:
            blocked.append('Only character level is supported for player stats.')
        else:
            lines.append('player_level = ' + comparison(rule['pstat']))
    if 'stat' in rule:
        stats = rule['stat'] if isinstance(rule['stat'], list) else [rule['stat']]
        for stat in stats:
            index, parameter = (stat['index'], stat.get('param'))
            if index == 14 and codes == ['gld']:
                lines.append('gold_amount = ' + comparison(stat))
                continue
            key = 'stat.' + str(index)
            if isinstance(parameter, list):
                lines.append(key + ' = { params = ' + array(parameter) + ', value = ' + comparison(stat) + ' }')
            else:
                lines.append(key + (f'.{parameter}' if parameter is not None else '') + ' = ' + comparison(stat))
    if 'area' in rule:
        if rule['area'] == {'NOT': towns}:
            lines.append('exclude_towns = true')
        else:
            blocked.append('Named-area selection is unsupported; only exclusion of the five towns is available.')
    condition_count = len(lines)
    for key in ('prefix_desc', 'suffix_desc', 'background', 'name_style'):
        if key in rule:
            notes.append(f'Unsupported appearance action `{key}` is omitted; its original value is preserved below.')
    if 'hide' in rule:
        lines.append('hide = ' + str(rule['hide']).lower())
    if 'notify' in rule:
        message = rule['notify']
        item_at = message.find('{name}')
        if item_at >= 0:
            active_colors = [match[1].lower().replace('grey', 'gray') for match in tag.finditer(message[:item_at]) if match[1].lower() in all_color_names]
            if active_colors:
                color = active_colors[-1]
                if color in colors:
                    lines.append('item_color = ' + quote(color))
                else:
                    notes.append(f'The notice item color `{color}` is unavailable for item_color; the normal ground-label color is used.')
        message = tag.sub(lambda match: '' if match[1].lower() in all_color_names else match[0], message)
        message = message.replace('{name}', '{item}')
        if not '{' not in message.replace('{item}', ''):
            raise ValueError('Unsupported or malformed rule value.')
        if not message.count('{item}') <= 1:
            raise ValueError('Unsupported or malformed rule value.')
        lines.append('notify = ' + quote(message))
        notes.append('Notice wording is retained; surrounding notice text uses standard gold. Chat notices occur for fresh drops, not inventory drops or repeatedly walking near an item.')
    if 'border' in rule:
        rgba = rule['border']
        nearest = min(colors, key=lambda name: sum(((actual - wanted) ** 2 for actual, wanted in zip(colors[name], rgba[:3]))))
        lines.append('border = ' + quote(nearest))
        notes.append(f'Border {rgba} mapped to `{nearest}`. Named borders have fixed opacity and two-pixel width.')
    if any((key in rule for key in ('name_override', 'prefix', 'suffix'))):
        prefix, suffix = (rule.get('prefix', ''), rule.get('suffix', ''))
        if rule.get('code') == 'gld' and '{name}' in rule.get('name_override', ''):
            blocked.append('For gold, Lua {name} is the numeric pile amount; the label template has no numeric-amount placeholder.')
        try:
            prefix = normalize_text(prefix, notes)
            suffix = normalize_text(suffix, notes)
            name = normalize_text(rule.get('name_override', '{item}'), notes)
            if prefix and (not prefix[-1].isspace()) and re.sub('\\{[^{}]+\\}', '', prefix):
                prefix += ' '
            if suffix and (not suffix[0].isspace()):
                suffix = ' ' + suffix
            lines.append('label = ' + quote(prefix + name + suffix))
        except ValueError as error:
            blocked.append(str(error))
    if len(lines) == condition_count:
        blocked.append('No supported ground-label or chat action remains.')
    if not condition_count and codes != 'allitems':
        blocked.append('No supported item condition remains.')
    return (lines, list(dict.fromkeys(blocked)), list(dict.fromkeys(notes)))
