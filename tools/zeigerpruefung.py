# zeigerpruefung.py ORDNER...: echte Mausposition gegen den gezeichneten Stern, je Lauf 5 Stellen.
# Offene Testlaeufe (tools/run_game.sh foto), Figur steuerbar in einer Stufe. Ueber Gegenstaenden ist der Stern rosa und wird nicht gefunden.
import sys,subprocess,re,os
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from live import Live
from PIL import Image
for T in sys.argv[1:]:
    n=os.path.basename(T); L=Live(T); e={k:v for k,v in L.env.items() if k!='LD_PRELOAD'}
    for i,m in enumerate(('-0.5,0.5','0.5,0.3','0,0','-0.3,-0.4','0.4,0.6')):
        subprocess.run(['python3','tools/live.py',T,'M='+m,'1',f'FOTO=z{i}'],capture_output=True)
        o=subprocess.run(['xdotool','getmouselocation'],env=e,capture_output=True,text=True).stdout
        g=re.search(r'x:(\d+) y:(\d+)',o); im=Image.open(f'{T}/z{i}.png').convert('RGB'); w,h=im.size
        if not g: print(n,m,'keine Mausposition',o); continue
        x,y=map(int,g.groups()); p=im.load(); r=70
        P=[(a,b) for a in range(max(0,x-r),min(w,x+r)) for b in range(max(0,y-r),min(h,y+r)) if p[a,b][0]>230 and p[a,b][1]>150 and p[a,b][2]<90]
        s=tuple(round(sum(q[k] for q in P)/len(P)) for k in (0,1)) if len(P)>60 else None
        print(n,(w,h),'Maus',(x,y),'Stern',s,'Abweichung',(s[0]-x,s[1]-y) if s else 'nicht gefunden',len(P))
