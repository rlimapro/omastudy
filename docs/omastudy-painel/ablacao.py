import sys;sys.path.insert(0,'.')
import trilha_sim as T
m=lambda v:sum(v)/len(v)
orig=T.ajusta
def nada(e,d): return {t.id:'completa' for t in e.ts},None,None
def so_prof(e,d): p,c,n=orig(e,d); return p,None,n
def so_cota(e,d): p,c,n=orig(e,d); return {t.id:'completa' for t in e.ts},c,n
for pv in (45,90,120,180):
    for nome,f in (('sem ajuste',nada),('com ajuste',orig)):
        T.ajusta=f;N=[];C=[];P1=[]
        for s in range(1,21):
            e,*_=T.simula(seed=s,verb=False,dias=pv,prova=pv)
            v=lambda t:t.k*(T.R_(pv-t.hr,t.hS) if t.hS else 1)
            N.append(100*sum(t.peso*v(t) for t in e.ts));C.append(100*sum(t.peso for t in e.ts if t.S))
        print(pv,nome,'nota esperada %.1f  cobertura %.0f'%(m(N),m(C)))
T.ajusta=orig
# intervalos de RLM sem faltas
import tabela
for d in (90,180):
    g=[]
    for s in range(1,21):
        e,*_=T.simula(seed=s,verb=False,dias=d,falha=0); c=sorted(e.diasc['RLM/Estat']); g.append(max(b-a for a,b in zip([-1]+c,c+[d])))
    print('RLM sem faltas',d,'media',m(g),'pior',max(g))
e=T.novo_est(T.EDITAL,T.NIV); T.repoe(e,0); print('volta 1:',sum(n for _,n,_ in e.volta),'focos', ' '.join(f'{x[:4]}{n}' for x,n,_ in e.volta)); print(T.Counter(x for x,_,_ in e.volta))
for pv in (45,90,120,180):
    e=T.novo_est(T.EDITAL,T.NIV,pv); p,c,n=T.ajusta(e,0); print(pv,'capacidade %.0f necessario %.0f'%(c,n),T.Counter(p.values()),'fora:',dict(T.Counter(t.d for t in e.ts if p[t.id]=='fora')))
