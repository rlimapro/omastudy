# Aplica a regra de A25 (passos de 5% para foreground) e mede nos fundos que a interface usa.
from papeis import *
def a25(c,fg,bgs,t):
    for pole in(fg,W,K):
        for i in range(21):
            x=mix(c,pole,i/20)
            if worst(x,bgs)>=t: return x
    return c
for nome,medidos in(("so background",lambda bg,sf:[bg]),("background e surface",lambda bg,sf:[bg,sf])):
    low=[];acc=[]
    for p in sorted(glob.glob('/usr/share/omarchy/themes/*/colors.toml')):
        d=tomllib.load(open(p,'rb'));n=p.split('/')[-2];bg=rgb(d['background']);fg=rgb(d['foreground']);ac=rgb(d['accent'])
        sf=mix(bg,fg,.06);sel=mix(bg,ac,.14)
        m=a25(rgb(d['muted']),fg,medidos(bg,sf),4.5)
        v=worst(m,[bg,sf,mix(bg,fg,.08),sel])
        if v<4.5: low.append((round(v,2),n))
        if cr(ac,sf)<3: acc.append((round(cr(ac,sf),2),n))
    print(nome,len(low),sorted(low)[:3],'accent cru <3 em surface',acc)
