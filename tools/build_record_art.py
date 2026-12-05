"""Build compact factual artwork-path defaults from extracted game metadata.
No sprite/image files are copied. Run with the extracted data directory.
"""
import argparse,csv,json,re
from pathlib import Path

def key(name):
    return re.sub('[^a-z0-9]+','_',name.lower().replace("'",'').replace('.','')).strip('_')

def main():
    parser=argparse.ArgumentParser();parser.add_argument('data',type=Path);args=parser.parse_args()
    data=args.data;categories={}
    for filename,category in [('weapons','weapon'),('armor','armor'),('misc','misc')]:
        for row in csv.DictReader((data/'global/excel'/f'{filename}.txt').open(encoding='utf-8-sig'),delimiter='\t'):
            if row.get('code'):categories[row['code']]=category
    result=[]
    for kind,table,mapping,code in [('unique','uniqueitems','uniques','code'),('set','setitems','sets','item')]:
        assets={k:v.get('normal','') for entry in json.loads((data/'hd/items'/f'{mapping}.json').read_text('utf-8-sig')) for k,v in entry.items()}
        seen=set()
        for row in csv.DictReader((data/'global/excel'/f'{table}.txt').open(encoding='utf-8-sig'),delimiter='\t'):
            slug=key(row.get('index',''));asset=assets.get(slug);category=categories.get(row.get(code))
            if not asset or not category or slug in seen:continue
            path=f'items/{category}/{asset}'
            if not (data/'hd/global/ui'/(path+'.sprite')).is_file():continue
            result.append({kind+'_'+slug:{'asset':path}});seen.add(slug)
    target=Path(__file__).resolve().parents[1]/'resources/index-art-defaults.json'
    target.write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n','utf-8')
    print(f'Wrote {len(result)} record artwork paths; no images redistributed.')

if __name__=='__main__':main()
