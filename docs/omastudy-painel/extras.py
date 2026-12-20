import trilha_sim as T, math, time
# vetores publicados em py-fsrs tests/test_basic.py (copiados do texto, nenhum pacote executado)
def mesmo_dia(S,D,g):
    k=math.exp(T.W[17]*(g-3+T.W[18]))*S**-T.W[19]
    if g>=2:k=max(k,1)
    S2=S*k; _,d=T.fsrs(S,D,1,g); return S2,d
S=D=None
for g,iv in zip([1,3,3,3,3,3],[0,0,1,3,8,21]):
    S,D=T.fsrs(None,None,0,g) if S is None else mesmo_dia(S,D,g) if iv==0 else T.fsrs(S,D,iv,g)
print('memo_state: S=%.5f (53.62691)  D=%.6f (6.3574867)'%(S,D))
S=D=None;ant=0
print('vetor p/ ReviewScheduler (uma revisao por dia, no vencimento, teto 60):')
for g in [3,3,2,1,3,4]:
    S,D=T.fsrs(S,D,ant,g);ant=T.intervalo(S);print('  nota',g,'S=%.4f D=%.4f intervalo=%d'%(S,D,ant))
for C in (30,60,120,180,240,270,300): print(C,'min ->',T.focos(C),'focos', end='; ')
print()
def media(**k):
    import statistics as st
    ac={}; J={1:[],3:[],6:[]};SS={1:[],3:[],6:[]};U=[];B=[];nov=[];gp=[];gr=[];A=[]
    for s in range(1,21):
        e,foc,back,uso,jac,sem,dd,atr=T.simula(seed=s,verb=False,**k)
        tot=sum(foc.values())
        for x in e.pd: ac.setdefault(x,[]).append(100*foc[x]/tot)
        for h in J: J[h]+= [a for a,_ in jac[h]]; SS[h]+=[a for a,_ in sem[h]]
        U.append(sum(uso)/len(uso));B.append(max(back));A.append(max(atr.values()))
        nov.append(sum(T.estado(t)=='novo' for t in e.ts))
        D=k.get('dias',90)
        gap=lambda x:max(b-a for a,b in zip([0]+sorted(dd[x]),sorted(dd[x])+[D]))
        gp.append(gap('Portugues'));gr.append(gap('RLM/Estat'))
    m=lambda v:sum(v)/len(v) if v else 0
    print(k,'\n ','; '.join(f'{x} {m(v):.1f} ({min(v):.1f}-{max(v):.1f})' for x,v in ac.items()))
    print('  revisao %.0f%%  fila max %d  atraso max %d  novos %.1f de 94  gap Port %.1f/%d RLM %.1f/%d'%(100*m(U),max(B),max(A),m(nov),m(gp),max(gp),m(gr),max(gr)),
      ' D+1/3/6 %.0f/%.0f/%.0f  semana %.0f/%.0f/%.0f'%tuple(100*m(v) for v in list(J.values())+list(SS.values())))
media(); media(falha=0); T.ESTAVEL=False; media(); media(falha=0); T.ESTAVEL=True
media(pessimo=True); media(dias=180); media(base=True)
# previsao de cobertura
for pv in (90,120,190):
    e=T.novo_est(T.EDITAL,T.NIV,pv); t0=time.time()
    import copy
    f=copy.deepcopy(e)
    for k in range(pv-21):
        for a in T.monta(f,k):
            if a[0]=='simulado': f.ult_sim=k;continue
            nq=int(T.NQ.get(a[0],0)*(a[2] if a[0]!='revisao' else 1)); T.registra(f,k,a,nq,T.dom(a[1]),3)
    fora=T.Counter(t.d for t in f.ts if t.S is None)
    print('prova em',pv,'fora na previsao inicial:',dict(fora),'%.1fs'%(time.time()-t0), 'peso coberto %.0f%%'%(100*sum(t.peso for t in f.ts if t.S)))
