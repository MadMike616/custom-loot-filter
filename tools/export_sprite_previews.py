"""Export every registered custom sprite and HTML-readable PNG previews."""
from pathlib import Path
import argparse,hashlib,json,re,shutil,struct
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]

def export(output):
    output=output.resolve();resources=ROOT/'resources'
    if output==resources.resolve() or output.is_relative_to(resources.resolve()):
        raise ValueError('Choose a preview folder outside the source resources')
    entries=re.findall(r'\{(\d+),"(data/hd/global/ui/d2rloader/custom-loot-filter/([^\"]+))",(\d+),(\d+),(\d+)\}',
                       (ROOT/'src/editor_sprites.hpp').read_text('utf-8'))
    if not entries:raise ValueError('No registered editor sprites found')
    version=re.search(r'project\(CustomLootFilter VERSION ([\d.]+)',(ROOT/'CMakeLists.txt').read_text()).group(1)
    (output/'sprites').mkdir(parents=True,exist_ok=True);(output/'png').mkdir(parents=True,exist_ok=True)
    manifest=[]
    for rid,game_path,filename,width,height,frames in entries:
        width,height,frames=map(int,(width,height,frames));source=resources/filename
        data=source.read_bytes()
        if struct.unpack_from('<4sHHIIII',data)!=(b'SpA1',31,width,width*frames,height,0,frames) or len(data)!=40+width*height*frames*4:
            raise ValueError(f'Invalid registered sprite: {filename}')
        atlas=Image.frombytes('RGBA',(width*frames,height),data[40:]);stem=Path(filename).stem
        native=output/'sprites'/filename;shutil.copy2(source,native)
        preview=output/'png'/(stem+'.png');atlas.crop((0,0,width,height)).save(preview)
        sheet=output/'png'/(stem+'.sheet.png') if frames>1 else preview
        if frames>1:atlas.save(sheet)
        # Verify exported images and binaries before publishing the manifest.
        assert native.read_bytes()==data
        assert Image.open(preview).convert('RGBA').tobytes()==atlas.crop((0,0,width,height)).tobytes()
        assert Image.open(sheet).convert('RGBA').tobytes()==atlas.tobytes()
        states=['normal','pressed','disabled','hovered'] if frames==4 else ['single'] if frames==1 else [f'frame-{i}' for i in range(frames)]
        manifest.append(dict(name=stem,resource_id=int(rid),game_path=game_path,width=width,height=height,frame_count=frames,
                             resolution='lowend' if '.lowend.' in filename else 'standard',states=states,
                             sprite=native.relative_to(output).as_posix(),preview=preview.relative_to(output).as_posix(),
                             sheet=sheet.relative_to(output).as_posix(),sha256=hashlib.sha256(data).hexdigest()))
    assert len({entry['game_path'] for entry in manifest})==len(manifest)
    document=dict(schema_version=1,plugin='Custom Loot Filter',plugin_id='custom-loot-filter',author='MadMike',version=version,
                  count=len(manifest),path_base='Paths are relative to this manifest folder',sprites=manifest)
    (output/'manifest.json').write_text(json.dumps(document,indent=2)+'\n',encoding='utf-8')
    (output/'README.md').write_text('''# Custom Loot Filter sprite previews

This folder contains every custom sprite registered by the plugin, in both standard and low-end sizes. `manifest.json` identifies the plugin version and lists each game resource path, dimensions, frame count, states and SHA-256.

- `sprites/` contains the exact native SpA1 files embedded in the DLL.
- `png/` contains a browser-readable first-frame preview for every sprite. Multi-frame resources also have a `.sheet.png` showing all states from left to right.
- Resolve each manifest `preview`, `sheet` and `sprite` URL relative to this folder. No local server or game resource loader is required for PNG images.

This folder is distributed inside the mod at `d2rloader/custom-sprites/custom-loot-filter/`. Other plugins use their own plugin-ID subfolder in the shared `d2rloader/custom-sprites/` directory. For an HTML page at the mod root, a panel preview can use:

```html
<img src="d2rloader/custom-sprites/custom-loot-filter/png/editor-panel.png" alt="Custom Loot Filter panel">
```

Regenerate this folder with the active plugin source's `tools/export_sprite_previews.py --output <this folder>` after changing sprites. The exporter updates its files without deleting unrelated content. The manifest is the current resource list; older unreferenced files need not be included by the HTML.

These are documentation/review copies. Runtime sprites remain embedded in the plugin DLL; this preview folder is not a game dependency. Original modal-button and arrow artwork derives from Diablo II: Resurrected; its original rights holders retain ownership. See [the plugin's third-party notices](../../plugins/custom-loot-filter/THIRD_PARTY_NOTICES.md).
''',encoding='utf-8')
    print(json.dumps(dict(output=str(output),version=version,sprites=len(manifest),png_previews=len(list((output/'png').glob('*.png'))))))

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--output',type=Path,required=True)
    export(parser.parse_args().output)
