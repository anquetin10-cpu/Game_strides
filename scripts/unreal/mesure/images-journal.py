# Lot M4 (mesure) : images par seconde d'un journal du jeu UE (compteur d'images [n] modulo 1000 et heure de chaque ligne).
# Usage : python3 scripts/unreal/mesure/images-journal.py <journal.log> [tranche_s=30] (lecture seule)
import re,sys,datetime
pat=re.compile(r'^\[(\d{4})\.(\d\d)\.(\d\d)-(\d\d)\.(\d\d)\.(\d\d):(\d{3})\]\[\s*(\d+)\]')
pts=[]
for line in open(sys.argv[1],errors='replace'):
    m=pat.match(line)
    if not m: continue
    g=list(map(int,m.groups()))
    t=datetime.datetime(*g[:6],microsecond=g[6]*1000).timestamp()
    pts.append((t,g[7]))
# unwrap frame counter mod 1000
fr=[];base=0;prev=None
for t,f in pts:
    if prev is not None and f<prev-500: base+=1000
    prev=f; fr.append((t,f+base))
step=float(sys.argv[2]) if len(sys.argv)>2 else 30
t0=fr[0][0];i=0;out=[]
import bisect
ts=[a for a,b in fr]
t=t0
while t<fr[-1][0]:
    a=bisect.bisect_left(ts,t); b=bisect.bisect_left(ts,t+step)-1
    if b>a and ts[b]>ts[a]:
        print(datetime.datetime.fromtimestamp(ts[a]).strftime('%H:%M:%S'), round((fr[b][1]-fr[a][1])/(ts[b]-ts[a]),1))
    t+=step
