# Lot M4 (mesure) : résumé lisible d'un rapport de plantage macOS (.ips) : exception, fil fautif et ses 28 premiers cadres.
# Usage : python3 scripts/unreal/mesure/piles-ips.py <rapport.ips> [...] (lecture seule)
import json,sys
for p in sys.argv[1:]:
    txt=open(p).read(); i=txt.index('\n'); hdr=json.loads(txt[:i]); d=json.loads(txt[i+1:])
    imgs=d.get('usedImages',[])
    ex=d.get('exception',{}); print('==',p, hdr.get('timestamp'), ex.get('type'), ex.get('signal'), ex.get('subtype'), 'faultThread', d.get('faultingThread'))
    print('termination', d.get('termination',{}).get('indicator'), 'vmregion', (d.get('vmRegionInfo') or '')[:200].replace('\n',' | '))
    t=d['threads'][d.get('faultingThread',0)]
    print('thread', t.get('name'), t.get('queue'))
    for f in t['frames'][:28]:
        im=imgs[f['imageIndex']]['name'] if f.get('imageIndex') is not None and f['imageIndex']<len(imgs) else '?'
        print('  ',im, f.get('symbol','?'), f.get('symbolLocation',''), f.get('sourceFile',''), f.get('sourceLine',''))
