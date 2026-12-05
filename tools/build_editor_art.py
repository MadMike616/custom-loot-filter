"""Build native SpA1 sheets from the retained UI source assets (Pillow needed)."""
from pathlib import Path
from functools import lru_cache
import struct
from PIL import Image, ImageDraw

ROOT=Path(__file__).resolve().parents[1]
RES=ROOT/'resources'

def read_sprite(path):
    data=path.read_bytes()
    magic,fmt,width,sheet,height,unused,count=struct.unpack_from('<4sHHIIII',data)
    assert magic==b'SpA1' and fmt==31 and sheet==width*count
    assert len(data)==40+sheet*height*4
    atlas=Image.frombytes('RGBA',(sheet,height),data[40:])
    return [atlas.crop((i*width,0,(i+1)*width,height)) for i in range(count)]

def write_sprite(path,frames):
    width,height=frames[0].size
    assert all(im.size==(width,height) for im in frames)
    atlas=Image.new('RGBA',(width*len(frames),height))
    for i,im in enumerate(frames):atlas.paste(im,(i*width,0))
    header=bytearray(40)
    struct.pack_into('<4sHHIIII',header,0,b'SpA1',31,width,atlas.width,height,0,len(frames))
    path.write_bytes(header+atlas.tobytes())

FRAME_REFERENCE='editor-panel-search'
FRAME_SIZE=(2040,1640)
FRAME_BAND=32
FRAME_CORNER=64

@lru_cache(maxsize=None)
def panel_source(name,size):
    # Each approved composition already has its panel's shape. Convert its
    # pixel density to the native size; allow only generation rounding in the
    # aspect ratio, so a shared square/portrait image cannot be reused here.
    with Image.open(RES/'source/panels'/(name+'.png')) as image:
        frame=image.convert('RGBA')
    ratio_error=abs((frame.width/frame.height)/(size[0]/size[1])-1)
    if ratio_error>0.003:
        raise ValueError(f'{name}: artwork aspect ratio differs from {size}')
    return frame.resize(size,Image.Resampling.LANCZOS)

def frame_span(image,size):
    # Crop the center of the native Codes edge, without scaling its thickness
    # or grain. Only larger future panels need repeated edge sections.
    width,height=size
    if width<=image.width and height<=image.height:
        x=(image.width-width)//2;y=(image.height-height)//2
        return image.crop((x,y,x+width,y+height))
    out=Image.new('RGBA',size)
    for y in range(0,height,image.height):
        for x in range(0,width,image.width):out.paste(image,(x,y))
    return out

def panel(name,size):
    frame=panel_source(name,size).copy()
    if name==FRAME_REFERENCE and size==FRAME_SIZE:return frame
    reference=panel_source(FRAME_REFERENCE,FRAME_SIZE)
    width,height=size;rw,rh=reference.size;b=FRAME_BAND;c=FRAME_CORNER
    if width<2*c or height<2*c:raise ValueError('Panel cannot contain the fixed Codes corners')
    for source,target in [((0,0,c,c),(0,0)),((rw-c,0,rw,c),(width-c,0)),
                          ((0,rh-c,c,rh),(0,height-c)),((rw-c,rh-c,rw,rh),(width-c,height-c))]:
        frame.paste(reference.crop(source),target)
    for source,target,extent in [
        ((c,0,rw-c,b),(c,0),(width-2*c,b)),
        ((c,rh-b,rw-c,rh),(c,height-b),(width-2*c,b)),
        ((0,c,b,rh-c),(0,c),(b,height-2*c)),
        ((rw-b,c,rw,rh-c),(width-b,c),(b,height-2*c)),
    ]:frame.paste(frame_span(reference.crop(source),extent),target)
    return frame

def button(frame,size):
    # Scale the end caps proportionally to height and extend only the middle.
    width,height=frame.size;new_width,new_height=size;cap=36
    new_cap=round(cap*new_height/height)
    out=Image.new('RGBA',size)
    for source,target in [((0,0,cap,height),(0,new_cap)),((cap,0,width-cap,height),(new_cap,new_width-new_cap)),((width-cap,0,width,height),(new_width-new_cap,new_width))]:
        out.paste(frame.crop(source).resize((target[1]-target[0],new_height),Image.Resampling.LANCZOS),(target[0],0))
    return out

def rule_rows(width=1300):
    frames=[]
    for fill,edge in [((22,22,22,245),(74,68,55,255)),((12,12,12,255),(130,112,72,255)),((16,16,16,240),(42,42,42,255)),((44,40,30,255),(165,142,90,255))]:
        frame=Image.new('RGBA',(width,54),fill)
        # Inset the far edge so native table clipping cannot trim the border.
        ImageDraw.Draw(frame).rectangle((1,1,width-4,52),outline=edge,width=2)
        frames.append(frame)
    return frames

def checkboxes(checked):
    frames=[]
    for fill,edge in [((16,16,16,255),(165,142,90,255)),((8,8,8,255),(205,180,128,255)),((16,16,16,240),(70,66,58,255)),((44,40,30,255),(235,205,145,255))]:
        frame=Image.new('RGBA',(40,40),fill);draw=ImageDraw.Draw(frame)
        draw.rectangle((0,0,39,39),outline=edge,width=2)
        if checked:draw.line([(8,20),(16,28),(33,9)],fill=edge,width=4)
        frames.append(frame)
    return frames

def scroll_track(height=1256):
    frame=Image.new('RGBA',(56,height),(10,10,10,245));draw=ImageDraw.Draw(frame)
    draw.rectangle((1,1,54,height-2),outline=(88,77,56,255),width=2)
    draw.rectangle((6,5,49,height-6),outline=(27,25,21,255),width=2)
    draw.rectangle((22,34,33,height-35),fill=(3,3,3,255),outline=(44,39,30,255),width=1)
    return [frame]

def faded(frames):
    out=[]
    for frame in frames:
        frame=frame.copy();frame.putalpha(frame.getchannel("A").point(lambda a: round(a*0.67)));out.append(frame)
    return out

def main():
    buttons=read_sprite(RES/'source/modal-button.sprite')
    assert len(buttons)==4
    for name,frames in [
        ('editor-bonus-link-move',rule_rows(60)),
        ('editor-bonus-link-move-muted',faded(rule_rows(60))),
        ('editor-bonus-up-muted',faded(read_sprite(RES/'source/scroll-up.sprite'))),
        ('editor-bonus-down-muted',faded(read_sprite(RES/'source/scroll-down.sprite'))),
        ('editor-bonus-link',rule_rows(96)),
        ('editor-bonus-row',rule_rows(1188)),
        ('editor-rule-row-muted',faded(rule_rows())),
        ('editor-boolean-key-muted',faded(rule_rows(490))),
        ('editor-bonus-link-muted',faded(rule_rows(96))),
        ('editor-bonus-row-muted',faded(rule_rows(1188))),
        ('editor-checkbox-on-muted',faded(checkboxes(True))),
        ('editor-checkbox-off-muted',faded(checkboxes(False))),
        ('editor-rule-heading-fold',rule_rows(1154)),
        ('editor-fold-button',checkboxes(False)),
        ('editor-panel-validation',[panel('editor-panel-validation',(1560,1040))]),
        ('editor-rule-row',rule_rows()),
        ('editor-boolean-key',rule_rows(490)),
        ('editor-rule-heading',rule_rows(1204)),
        ('editor-rule-up',read_sprite(RES/'source/scroll-up.sprite')),
        ('editor-rule-down',read_sprite(RES/'source/scroll-down.sprite')),
        ('editor-checkbox-off',checkboxes(False)),
        ('editor-checkbox-on',checkboxes(True)),
        ('editor-scroll-track',scroll_track()),
        ('editor-search-scroll-track',scroll_track(1128)),
        ('editor-summary-scroll-track',scroll_track(316)),
        ('editor-panel-tall',[panel('editor-panel-tall',(1560,1640))]),
        ('editor-panel-search',[panel('editor-panel-search',(2040,1640))]),
        ('editor-panel',[panel('editor-panel',(1560,820))]),
        ('editor-preview-panel',[panel('editor-preview-panel',(390,510))]),
        ('editor-help-panel',[panel('editor-help-panel',(720,820))]),
        ('editor-list-button',[button(frame,(448,60)) for frame in buttons]),
        ('editor-header-button',[button(frame,(336,60)) for frame in buttons]),
        ('editor-parameter-match',[button(frame,(880,60)) for frame in buttons]),
        ('editor-action-button',[button(frame,(416,64)) for frame in buttons]),
    ]:
        write_sprite(RES/(name+'.sprite'),frames)
        half=[im.resize((im.width//2,im.height//2),Image.Resampling.LANCZOS) for im in frames]
        write_sprite(RES/(name+'.lowend.sprite'),half)
        atlas=Image.new('RGBA',(frames[0].width*len(frames),frames[0].height))
        for i,im in enumerate(frames):atlas.paste(im,(i*im.width,0))
        atlas.save(RES/(name+'-preview.png'))
    print('Built panel and four-state buttons in standard and low-end sizes.')

if __name__=='__main__':main()
