"""20 sementes: distribuicao, intervalos, estabilidade. python3 tabela.py"""
import trilha_sim as T,sys
m=lambda v:sum(v)/len(v) if v else 0
def roda(nome,detalhe=True,**k):
    D=k.get('dias',90);F={};GC={};G={};U=[];B=[];A=[];N=[];J={1:[],3:[],6:[]};W=0;ac=T.Counter();dl=[];cob=[];dv=[];dm=[];ns=[]
    for s in range(1,21):
        e,foc,back,uso,jac,sem,dd,atr=T.simula(seed=s,verb=False,**k)
        tot=sum(foc.values()); g=lambda c:max(b-a for a,b in zip([-1]+sorted(c),sorted(c)+[D]))
        for x in e.pd:
            F.setdefault(x,[]).append(100*foc[x]/tot);G.setdefault(x,[]).append(g(dd[x]));GC.setdefault(x,[]).append(g(e.diasc[x])); dl.append((x,D/max(1,len(e.diasc[x]))))
        for h in J:J[h]+=[a for a,_ in jac[h]]
        U.append(m(uso));B.append(max(back));A.append(max(list(atr.values())+[0]));N.append(T.Counter(t.d for t in e.ts if t.S is None));W=max(W,e.wip);ac+=e.cont
        cob.append(sum(t.peso for t in e.ts if t.S)); v=sorted(e.voltas.values()); dv+=[b-a for a,b in zip(v,v[1:])]
        dm.append(sum(T.estado(t)=='dominado' for t in e.ts)); ns.append(len(e.sims))
    print(f'\n== {nome}\n  revisao {100*m(U):.0f}% | fila max {max(B)} | atraso max {max(A)} | sem concluir {m([sum(n.values()) for n in N]):.1f}/94 | cobertura {100*m(cob):.0f}% ({100*min(cob):.0f}-{100*max(cob):.0f}) | dominados {m(dm):.0f} | D+1/3/6 '+'/'.join('%.0f'%(100*m(v)) for v in J.values())+f' | em estudo max/disc {W} | volta: {m(dv):.1f} dias ({min(dv)}-{max(dv)}) | simulados {m(ns):.1f} | {dict(ac)}')
    if detalhe:
        for x in F: print(f'{x:11}{m(F[x]):5.1f} ({min(F[x]):.1f}-{max(F[x]):.1f})  a cada {m([b for a,b in dl if a==x]):.1f} d | maior intervalo estudo: media {m(GC[x]):.1f} pior {max(GC[x])} | com revisao {m(G[x]):.1f}/{max(G[x])} | faltam {m([n[x] for n in N]):.1f}')
if __name__=='__main__':
    roda('sem data, 90 dias'); roda('sem data, 180 dias',dias=180); roda('sem data, 180, sem faltas',False,dias=180,falha=0)
    roda('base 3h/sem, 90',False,base=True); roda('acoes+pre-requisitos+base, 180',base=True,acoes=True,dias=180)
    roda('sempre erra, 180',False,dias=180,pessimo=True); roda('12 dias parado, 90',False,buraco=(40,52)); roda('2 disciplinas, 90',edital=T.EDITAL[:2])
    for p in (45,90,120,180): roda(f'prova no dia {p}',p==120,dias=p,prova=p)
    roda('data inserida no dia 60 (prova 150) e removida no 100',False,**T.CEN['com_e_sem'])
