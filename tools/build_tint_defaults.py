"""MadMike / MIT. Collect factual stock HD coloring parameters, without artwork."""
from pathlib import Path
import argparse, csv, json
from add_pause_button import Reader, walk, name

def plain(node):
    if isinstance(node.value, dict): return {key: plain(value) for key, value in node.value.items()}
    if isinstance(node.value, list): return [plain(value) for value in node.value]
    return node.value

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('data', type=Path, help='Extracted game data directory')
    args = parser.parse_args()
    layout = args.data / 'global/ui/layouts/globaldatahd.json'
    root = Reader(layout.read_text('utf-8-sig')).root()
    helpers = [node for node in walk(root) if name(node) == 'SpriteColoringHelper']
    if len(helpers) != 1: raise ValueError('Expected exactly one stock coloring helper')
    fields = plain(helpers[0].value['fields'])
    fields = {key: fields[key] for key in ['colorRange', 'colorTransform', 'colorRangeOverride', 'colorTransformOverride']}
    for transform in fields['colorTransform']: transform.pop('comment', None)
    for _, _, transform in fields['colorTransformOverride']: transform.pop('comment', None)
    with (args.data / 'global/excel/colors.txt').open(encoding='utf-8-sig', newline='') as file:
        codes = [row['Code'] for row in csv.DictReader(file, delimiter='\t') if row.get('Code')]
    if len(codes) != len(fields['colorTransform']): raise ValueError('Color codes and transforms differ in length')
    result = {'colorCodes': codes, 'fields': fields}
    output = Path(__file__).resolve().parents[1] / 'resources/item-tint-defaults.json'
    output.write_text(json.dumps(result, ensure_ascii=False, separators=(',', ':')) + '\n', encoding='utf-8')
    print(f'Wrote {len(codes)} colors, {len(fields["colorRange"])} ranges, '
          f'{len(fields["colorRangeOverride"])} range overrides, {len(fields["colorTransformOverride"])} transform overrides')

if __name__ == '__main__': main()
