"""MadMike / MIT. Insert the editor row without reformatting the native layout.
The native format permits comments and trailing commas. No game is launched.
"""
from dataclasses import dataclass
from pathlib import Path
import argparse,json

ROUTE='PanelManager:ClosePanel:custom-loot-filter-editor/OpenFromPause'

@dataclass
class Node:
    start:int
    end:int
    value:object

class Reader:
    def __init__(self,text):self.text=text;self.at=0;self.decoder=json.JSONDecoder()
    def space(self):
        while self.at<len(self.text):
            if self.text[self.at].isspace():self.at+=1
            elif self.text.startswith('//',self.at):
                end=self.text.find('\n',self.at);self.at=len(self.text) if end<0 else end+1
            elif self.text.startswith('/*',self.at):
                end=self.text.find('*/',self.at+2)
                if end<0:raise ValueError('Unterminated layout comment')
                self.at=end+2
            else:break
    def take(self,c):
        self.space()
        if self.at<len(self.text) and self.text[self.at]==c:self.at+=1;return True
        return False
    def read(self,depth=0):
        if depth>64:raise ValueError('Layout nesting is too deep')
        self.space();start=self.at
        if self.take('{'):
            value={}
            while not self.take('}'):
                key=self.read(depth+1)
                if not isinstance(key.value,str) or key.value in value or not self.take(':'):raise ValueError('Invalid layout member')
                value[key.value]=self.read(depth+1)
                if not self.take(','):
                    if not self.take('}'):raise ValueError('Unterminated layout object')
                    break
        elif self.take('['):
            value=[]
            while not self.take(']'):
                value.append(self.read(depth+1))
                if not self.take(','):
                    if not self.take(']'):raise ValueError('Unterminated layout array')
                    break
        else:value,self.at=self.decoder.raw_decode(self.text,self.at)
        return Node(start,self.at,value)
    def root(self):
        node=self.read();self.space()
        if self.at!=len(self.text):raise ValueError('Unexpected text after layout')
        return node

def walk(node):
    yield node
    values=node.value.values() if isinstance(node.value,dict) else node.value if isinstance(node.value,list) else []
    for value in values:yield from walk(value)

def name(node):
    return node.value.get('name',Node(0,0,None)).value if isinstance(node.value,dict) else None

def patched(text):
    root=Reader(text).root()
    existing=[n for n in walk(root) if name(n)=='Row Custom Loot Filter']
    if existing:
        routes=[n.value['onClickMessage'].value for n in walk(existing[0]) if isinstance(n.value,dict) and 'onClickMessage' in n.value]
        captions=[n.value['textString'].value for n in walk(existing[0]) if isinstance(n.value,dict) and 'textString' in n.value]
        if len(existing)==1 and routes==[ROUTE] and captions==['Custom Loot Filter']:return text
        raise ValueError('An existing Custom Loot Filter row has another action')
    tables=[n for n in walk(root) if name(n)=='PauseTableExtra']
    if len(tables)>1:raise ValueError('Ambiguous extra pause tables; layout was not changed')
    if tables:
        rows=tables[0].value['children'].value
        loot=[n for n in rows if name(n)=='Row Loot Filter'];chronicle=[n for n in rows if name(n)=='Row Chronicle']
        if len(loot)!=1 or len(chronicle)!=1 or rows.index(loot[0])>=rows.index(chronicle[0]):raise ValueError('Cannot identify the requested menu position')
        template,before,button_name=loot[0],chronicle[0],'LootFilter'
    else:
        # A fresh mod does not need either of the other plugins or their rows.
        tables=[n for n in walk(root) if name(n)=='PauseTable']
        if len(tables)!=1:raise ValueError('Expected a standard PauseTable; layout was not changed')
        rows=tables[0].value['children'].value
        returns=[n for n in rows if name(n)=='Row Return to Game']
        if len(returns)!=1:raise ValueError('Cannot identify the Return to Game row')
        template=before=returns[0];button_name='ReturnToGame'
    buttons=[n for n in walk(template) if name(n)==button_name]
    if len(buttons)!=1:raise ValueError('Cannot identify the template pause button')
    button=buttons[0];fields=button.value['fields'].value
    if fields['onClickMessage'].value not in ('PausePanelMessage:OpenLootFilter','PausePanelMessage:Close'):
        raise ValueError('Unexpected template action; layout was not changed')
    changes=[(template.value['name'],'Row Custom Loot Filter'),(button.value['name'],'CustomLootFilter'),
        (fields['textString'],'Custom Loot Filter'),(fields['onClickMessage'],ROUTE)]
    row=text[template.start:template.end]
    for node,value in sorted(changes,key=lambda pair:pair[0].start,reverse=True):
        a,b=node.start-template.start,node.end-template.start;row=row[:a]+json.dumps(value,ensure_ascii=False)+row[b:]
    start=before.start;line=text.rfind('\n',0,start)+1;indent=text[line:start]
    if indent.strip():raise ValueError('The insertion row must start on its own line')
    newline='\r\n' if '\r\n' in text else '\n'
    result=text[:start]+row+','+newline+indent+text[start:]
    verified=Reader(result).root()
    order=[name(n) for n in next(n for n in walk(verified) if name(n)==name(tables[0])).value['children'].value]
    assert order[order.index(name(before))-1]=='Row Custom Loot Filter'
    return result

def main():
    parser=argparse.ArgumentParser();parser.add_argument('layout',type=Path);parser.add_argument('--output',type=Path,required=True);args=parser.parse_args()
    if args.output.resolve()==args.layout.resolve():parser.error('Use a separate output path; back up and replace the original after reviewing the prepared copy')
    data=args.layout.read_bytes();text=data.decode('utf-8-sig');result=patched(text)
    args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_bytes((b'\xef\xbb\xbf' if data.startswith(b'\xef\xbb\xbf') else b'')+result.encode('utf-8'))
    print(f'Prepared {args.output}; existing row order and unrelated fields preserved.')

if __name__=='__main__':main()
