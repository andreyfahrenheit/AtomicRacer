import struct, numpy as np
from PIL import Image
import os, sys
HERE=os.path.dirname(os.path.abspath(__file__)); SPR=os.path.join(HERE,'sprites')+'/'; OUT=os.path.join(HERE,'..')+'/'
TRACK_FILE=os.path.join(HERE,'r')   # файл "r" з оригінального JAR (потрібен лише для перегенерації трас)
def jdiv(a,b):
    q=abs(a)//abs(b); return q if (a>=0)==(b>0) else -q
# ---------- tracks ----------
o=0
d=open(TRACK_FILE,'rb').read() if os.path.exists(TRACK_FILE) else None
if d is not None:
    global_o=0
    def u16():
        global o; v=(d[o]<<8)|d[o+1]; o+=2; return v
    def resample(keys, vals):
        K=[k<<15 for k in keys]; V=[v<<12 for v in vals]
        n=1+((K[-1]-K[0]+32767)>>15); out=[]; s=0
        for k in range(n):
            p=k<<15
            while s<len(K)-1 and K[s+1]<p: s+=1
            if K[s]>=p: out.append(V[0])
            elif s>=len(K)-1 or K[-1]<=p: out.append(V[-1])
            else:
                dk=K[s+1]-K[s]; t=p-K[s]; out.append(jdiv((dk-t)*V[s]+t*V[s+1],dk))
        return out
    lines=['// Згенеровано gen.py з файлу "r" оригінального JAR: ключові точки трас у сирому вигляді.',
           '// Кожна крива: n, ключі[n] (позиція, 1 = 32768 од. світу), значення[n] (int8, 1 = 4096 од.).',
           '// Порядок кривих у рівні: центр X, ширина, висота.','#pragma once','']
    blob=[]; offs=[]
    for lvl in range(5):
        for k in range(3):
            n=u16(); keys=[u16() for _ in range(n)]
            n2=u16(); vals=list(struct.unpack('%db'%n2,d[o:o+n2])); o+=n2
            assert n==n2 and keys[0]==0 and max(keys)<256
            offs.append(len(blob)); blob+= [n]+keys+[v&255 for v in vals]
    lines.append('const uint8_t TRACK_DATA[%d] PROGMEM = {%s};'%(len(blob),','.join(map(str,blob))))
    lines.append('const uint16_t TRACK_OFS[15] PROGMEM = {%s};'%','.join(map(str,offs)))
    QV=[[0]*17 for _ in range(4)]; QD=[[0]*17 for _ in range(4)]
    def jd(a,b): return jdiv(a,b)
    for k in range(17):
        v1=(k<<12)>>4; v2=(v1*v1)>>12; v3=(v2*v1)>>12; v4=4096-v1
        QV[0][k]=jd((((v4*v4)>>12)*v4)>>12,6); QV[1][k]=jd((16384-6*v2)+3*v3,6); QV[2][k]=jd(((4096+3*v1)+3*v2)-3*v3,6); QV[3][k]=jd(v3,6)
        QD[0][k]=(-((v1-4096)*(v1-4096)))>>16; QD[1][k]=((3*v2)-(4*v1))>>4; QD[2][k]=((4096+2*v1)-3*v2)>>4; QD[3][k]=v2>>4
    lines.append('// Ваги кубічного B-сплайна (клас q): значення і похідна, 17 кроків.')
    lines.append('const int16_t SPL_V[4][17] PROGMEM = {%s};'%','.join('{%s}'%','.join(map(str,r)) for r in QV))
    lines.append('const int16_t SPL_D[4][17] PROGMEM = {%s};'%','.join('{%s}'%','.join(map(str,r)) for r in QD))
    open(OUT+'tracks.h','w').write('\n'.join(lines)+'\n')
# ---------- graphics (з папки sprites/) ----------
# Формат PNG: прозорий = не малюється, білий = світлий піксель, чорний = темний піксель.
g=['// Згенеровано tools/gen.py з tools/sprites/*.png. Формат: w, h, рядки (MSB зліва), маска.','#pragma once','']
def bits(px):
    h,w=px.shape; bw=(w+7)//8; out=[]
    for y in range(h):
        for bx in range(bw):
            v=0
            for b in range(8):
                x=bx*8+b
                if x<w and px[y,x]: v|=0x80>>b
            out.append(v)
    return out
def load(path):
    a=np.array(Image.open(path).convert('RGBA'))
    m=a[...,3]>0; px=m&(a[...,0]>128); return px,m
seen={}
def emit(name,px,m):
    h,w=px.shape
    spans=[]; convex=True
    for y in range(h):
        xs=np.nonzero(m[y])[0]
        if len(xs)==0: spans+= [1,0]; continue
        if xs[-1]-xs[0]+1!=len(xs): convex=False
        spans+=[int(xs[0]),int(xs[-1])]
    bw=(w+7)//8
    if convex and 2<bw:   # маска як (початок, кінець) рядка — компактніше для машин
        body=','.join(map(str,[w|0x80,h]+bits(px)+spans))
    else:
        body=','.join(map(str,[w,h]+bits(px)+bits(m)))
    if body in seen: g.append('#define %s %s   // однаковий кадр — дані не дублюються'%(name,seen[body])); return
    seen[body]=name
    g.append('const uint8_t %s[] PROGMEM = {%s};'%(name,body))
# Кадри гравця: player_1 (середній поворот), player_2 (легкий), player_3 (прямо). Різкий кадр player_0 прибрано.
PF=['player_1','player_2','player_3']
for n in PF:
    px,m=load(SPR+n+'.png'); emit('SPR_'+n.upper(),px,m)
g.append('const uint8_t* const SPR_PLAYER[3] PROGMEM = {SPR_PLAYER_1,SPR_PLAYER_2,SPR_PLAYER_3};')
# Точка прив'язки гравця: центр задньої частини машини. Шукаємо зсув кожного кадру відносно
# кадру «прямо» за збігом нижньої половини силуету, щоб корпус не стрибав при зміні кадру.
ms=[load(SPR+n+'.png')[1] for n in PF]; ref=ms[-1]; H,W=ref.shape; ax=[]
for i in range(len(PF)):
    m=ms[i]; best=(-1,0)
    for dx in range(-W,m.shape[1]):
        sc=0
        for y in range(H//2,H):
            for x in range(W):
                if ref[y,x] and 0<=x+dx<m.shape[1] and m[y,x+dx]: sc+=1
        if sc>best[0]: best=(sc,dx)
    ax.append(W//2+best[1])
g.append('const uint8_t PLAYER_AX[3] PROGMEM = {%s};   // центр задньої частини в кожному кадрі'%','.join(map(str,ax)))
print('player anchors',ax)
for v in ['rear','front']:
    for lod in ['near','mid','far']:
        px,m=load(SPR+'%s_%s.png'%(v,lod)); emit('SPR_%s_%s'%(v.upper(),lod.upper()),px,m)
    g.append('const uint8_t* const SPR_%s[3] PROGMEM = {SPR_%s_NEAR,SPR_%s_MID,SPR_%s_FAR};'%((v.upper(),)*4))
px,m=load(SPR+'font_digits.png'); emit('FONT_DIGITS',px,m)
px,m=load(SPR+'font_labels.png')
cells=[(0,0),(23,0),(0,9),(23,18)]   # GO!!, km/h, GEAR:, BONUS (POS: і LAP не використовуються)
emit('FONT_LABELS',np.vstack([px[y:y+9,x:x+23] for x,y in cells]),np.vstack([m[y:y+9,x:x+23] for x,y in cells]))
FONT35=[31599, 11415, 29671, 29391, 23497, 31183, 31215, 29330, 31727, 31695, 11245, 27566, 14627, 27502, 31143, 31140, 14699, 23533, 29847, 4714, 23469, 18727, 24557, 27501, 11114, 27556, 11123, 27565, 14478, 29842, 23407, 23402, 23549, 23213, 23186, 29351, 9346, 448]
# Фони: смуга 96x24 у форматі екрана (3 сторінки по 8 рядків, біт0 = верхній рядок).
# Якщо файл 96x64 (повна висота, як в оригіналі), вирізається смуга з рядка top.
def strip(fn, top):
    im=np.array(Image.open(SPR+fn).convert('L'))>128
    H,W=im.shape; assert W==96 and H in (24,64), fn+' має бути 96x24 або 96x64'
    if H==64: im=im[top:top+24]
    vb=[]
    for p in range(3):
        for x in range(96):
            v=0
            for b in range(8):
                if im[p*8+b,x]: v|=1<<b
            vb.append(v)
    return vb
BGS=[('BG_CITY','bg_city.png',17),('BG_MOUNT','bg_mount.png',13)]   # top: рядок смуги у 64-рядковій сцені оригіналу
g.append('// Фони 96x24; BG_TOP — на якій висоті сцени (0..63) починається смуга.')
for name,fn,top in BGS:
    vb=strip(fn,top); g.append('const uint8_t %s[288] PROGMEM = {%s};'%(name,','.join(map(str,vb))))
g.append('const uint8_t* const BG_LIST[2] PROGMEM = {BG_CITY, BG_MOUNT};')
g.append('const uint8_t BG_TOP[2] PROGMEM = {%s};'%','.join(str(t) for _,_,t in BGS))
g.append('// Шрифт 3x5 для меню: 0-9, A-Z, !, - (15 біт: рядки зверху вниз, біт2 рядка = лівий піксель).')
g.append('const uint16_t FONT35[%d] PROGMEM = {%s};'%(len(FONT35),','.join(map(str,FONT35))))
open(OUT+'gfx.h','w').write('\n'.join(g)+'\n')
print('gfx.h ok')
