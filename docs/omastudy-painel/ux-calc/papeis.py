import tomllib,glob,os,math,sys
def rgb(h): h=h.lstrip('#'); return tuple(int(h[i:i+2],16) for i in(0,2,4))
def hx(c): return '#%02x%02x%02x'%tuple(c)
def mix(a,b,t): return tuple(round(x+(y-x)*t) for x,y in zip(a,b))
def lin(v): v/=255; return v/12.92 if v<=.04045 else((v+.055)/1.055)**2.4
def L(c): r,g,b=map(lin,c); return .2126*r+.7152*g+.0722*b
def cr(a,b): x,y=sorted((L(a),L(b)),reverse=True); return (x+.05)/(y+.05)
def oklab(c):
    r,g,b=map(lin,c)
    l=(.4122214708*r+.5363325363*g+.0514459929*b)**(1/3);m=(.2119034982*r+.6806995451*g+.1073969566*b)**(1/3);s=(.0883024619*r+.2817188376*g+.6299787005*b)**(1/3)
    return(.2104542553*l+.7936177850*m-.0040720468*s,1.9779984951*l-2.4285922050*m+.4505937099*s,.0259040371*l+.7827717662*m-.8086757660*s)
def dE(a,b): return math.dist(oklab(a),oklab(b))
W=(255,255,255);K=(0,0,0)
def worst(c,bs): return min(cr(c,b) for b in bs)
def ensure(c,bs,t):
    pole=max((W,K),key=lambda p:worst(p,bs))
    for i in range(51):
        x=mix(c,pole,i/50)
        if worst(x,bs)>=t: return x
    return pole
PREF={'teoria':['blue','accent','cyan'],'questoes':['green','cyan','blue'],'revisao':['yellow','red','magenta'],'simulado':['magenta','cyan','red']}
def roles(d):
    g=lambda k,f=None: rgb(d.get(k) or f)
    bg=g('background');fg=g('foreground');ac=g('accent')
    R={}
    R['fundo']=bg
    R['painel']=g('dark_background',hx(mix(bg,K,.2)))
    R['cartao']=mix(bg,fg,.08)
    R['selecao']=mix(bg,ac,.14)
    S=list(R.values())
    R['texto']=ensure(fg,S,7)
    R['texto2']=ensure(g('muted',d['foreground']),S,4.5)
    R['destaque']=ensure(ac,S,4.5)
    R['sobreDestaque']=max((bg,W,K),key=lambda c:cr(c,R['destaque'])) if cr(bg,R['destaque'])<4.5 else bg
    R['linha']=mix(bg,fg,.14)
    R['contorno']=ensure(g('muted',d['foreground']),S,3)
    R['trilho']=mix(bg,fg,.14)
    R['ok']=ensure(g('green'),S,4.5);R['erro']=ensure(g('red'),S,4.5);R['aviso']=ensure(g('yellow'),S,4.5)
    ch=[]
    for k,p in PREF.items():
        cs=[ensure(g(x),S,4.5) for x in p]
        pick=next((c for c in cs if all(dE(c,o)>=.06 for o in ch)),None)
        R['tipo_'+k]=pick or R['texto'];R['_'+k]=p[cs.index(pick)] if pick else 'texto'
        if pick: ch.append(pick)
    R['calor']=[R['trilho']]+[mix(R['trilho'],R['destaque'],t) for t in(.3,.53,.76,1)]
    return R,S
if __name__=='__main__':
    print('tema modo | texto texto2(bruto muted) destaque sobre contorno ok erro aviso | t q r s | calor | nomes')
    for p in sorted(glob.glob('/usr/share/omarchy/themes/*/colors.toml')):
        d=tomllib.load(open(p,'rb'));R,S=roles(d);n=p.split('/')[-2];bg=R['fundo']
        f=lambda k:f"{worst(R[k],S):.1f}"
        print(n,d.get('mode'),'|',f('texto'),f('texto2'),'(%.1f)'%cr(rgb(d['muted']),bg),f('destaque'),'(%.1f)'%cr(rgb(d['accent']),bg),'%.1f'%cr(R['sobreDestaque'],R['destaque']),f('contorno'),f('ok'),f('erro'),f('aviso'),'|',*[f('tipo_'+k) for k in PREF],'bruto',*['%.1f'%cr(rgb(d[c]),bg) for c in('blue','green','yellow','magenta')],'|',*['%.2f'%cr(a,b) for a,b in zip(R['calor'],R['calor'][1:])],'|',*[R['_'+k] for k in PREF], 'dEmin %.3f'%min(dE(R['tipo_'+a],R['tipo_'+b]) for a in PREF for b in PREF if a<b))
        if n in sys.argv[1:]: print({k:(hx(v) if isinstance(v,tuple) else [hx(x) for x in v] if isinstance(v,list) else v) for k,v in R.items()})
