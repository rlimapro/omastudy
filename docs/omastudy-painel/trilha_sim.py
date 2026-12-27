"""Simulacao da trilha do Omastudy. Uso: python3 trilha_sim.py [cenario|todos]"""
import math, random, copy, sys
from collections import defaultdict, Counter
# ---------- constantes ----------
CORTE=.8   # chance de cumprir o dia inteiro
FOCO, PAUSA, LONGA, CICLO = 25, 5, 15, 4
CAP = {0:270,1:270,2:270,3:270,4:270,5:300,6:120}   # min por dia da semana
TIPO = {0:'N',1:'N',2:'N',3:'N',4:'N',5:'S',6:'L'}  # Normal, Simulado, Leve
TETO_REV, TETO_REV_CHEIO, TETO_REV_FINAL, ACUMULO = .40, .60, .60, 3
ATRASO_MAX, FALHAS, REFORCO = 7, 6, 50
MIN_REV, MAX_DISC, REAP = 12, 4, 1.15
# ciclo: volta = 3 focos por disciplina (12 a 40); minimo de focos por volta conforme a nota 0..5
VOLTA_POR_DISC, VOLTA_MIN, VOLTA_MAX, MIN_VOLTA, MAXF_FRACA = 3, 12, 40, (4,4,2,1,1,1), 2
PROTECAO = None   # protecao de 7 dias: testada e descartada (F25)
RESERVA_REV, FOLGA, EXPRESSO, CUSTO_SIM, MIN_POR_Q, NPROVA = .30, .25, (25,25), 7, 1.75, 120
TEORIA = {'baixa':100,'media':50,'alta':0}
QUEST  = {'baixa':50,'media':50,'alta':25}
PRIOR_N, DECAI = 15, .98
RETENCAO, INTERVALO_MAX = .90, 60
BASE_MIN_SEM = 180
W=(0.212,1.2931,2.3065,8.2956,6.4133,0.8334,3.0194,0.001,1.8722,0.1666,0.796,1.4835,0.0614,0.2629,
   1.6483,0.6014,1.8729,0.5425,0.0912,0.0658,0.1542)
# ---------- FSRS-6 ----------
DEC=-W[20]; FAT=.9**(1/DEC)-1
clD=lambda d:min(10,max(1,d))
def R_(t,S): return (1+FAT*t/S)**DEC
def D0(g): return W[4]-math.exp(W[5]*(g-1))+1
def fsrs(S,D,t,g):
    if S is None: return max(W[g-1],.001), clD(D0(g))
    r=R_(t,S)
    if g==1: S2=min(W[11]*D**-W[12]*((S+1)**W[13]-1)*math.exp((1-r)*W[14]), S/math.exp(W[17]*W[18]))
    else: S2=S*(1+math.exp(W[8])*(11-D)*S**-W[9]*(math.exp((1-r)*W[10])-1)*(W[15] if g==2 else 1)*(W[16] if g==4 else 1))
    d=D+(10-D)*(-W[6]*(g-3))/9
    return max(S2,.001), clD(W[7]*D0(4)+(1-W[7])*d)
def intervalo(S): return min(INTERVALO_MAX,max(1,round(S/FAT*(RETENCAO**(1/DEC)-1))))
# ---------- regras puras ----------
def focos(m):
    n=0;t=0
    while True:
        add=FOCO+(0 if n==0 else (LONGA if n%CICLO==0 else PAUSA))
        if t+add>m: return n
        t+=add;n+=1
def arr(m): return max(1,round(m/FOCO)) if m>0 else 0
def q_liq(c,e,b,k=2):
    n=c+e+b; return max(0,min(1,(c-e/(k-1))/n)) if n else 0
def nota_questoes(q): return 1 if q<.30 else 2 if q<.55 else 3 if q<.80 else 4
def nota(auto,n,q):
    if n<5: return auto
    g=nota_questoes(q)
    if n<10: g=max(g,auto-1)
    return min(auto,g)
class T: pass
def dom(t): return t.A/t.N
def faixa(x): return 'baixa' if x<.5 else 'media' if x<.66 else 'alta'
def novo_resultado(t,n,q):
    f=DECAI**n; t.A=t.A*f+n*q; t.N=t.N*f+n; t.nreal+=n
def estado(t):
    if t.S is not None: return 'dominado' if dom(t)>=.75 and t.S>=21 and t.nreal>=30 else 'revisao'
    return 'estudo' if t.teo>0 or t.fix>0 else 'novo'
def mk(edital,niveis):
    ts=[];tot=sum(q for _,q,_ in edital)
    for d,q,n in edital:
        for i in range(n):
            t=T();t.id=len(ts);t.d=d;t.i=i;t.peso=q/tot/n;d0=.10+.16*niveis[d]
            t.A=PRIOR_N*d0;t.N=PRIOR_N;t.nreal=0;t.teo=t.fix=0;t.S=t.D=None;t.rev=t.due=None;t.cont=None
            fx=faixa(d0);t.mt=TEORIA[fx];t.mq=QUEST[fx];t.pre=[];t.reap=1;t.preb=0;t.falhas=0;t.ref=0
            ts.append(t)
    return ts
class Est: pass
def prio(t,d):
    urg=1 if t.cont is None else 1+min(d-t.cont,30)/30
    return t.peso*max(.10,1-dom(t))*urg*t.reap
def fase(e,d):
    if e.prova is None: return 'normal'
    f=e.prova-d
    if f<=0: return 'fim'
    if f==1: return 'vespera'
    reta=min(21,max(7,int(.2*(e.prova-e.ini))) if e.prova-e.ini>=28 else int(.25*(e.prova-e.ini)))  # um quinto do tempo com a prova conhecida, uma semana ao menos
    return 'ultima' if f<=min(7,reta) else 'final' if f<=reta else 'normal'
def media_dom(e,x): return sum(dom(t)*t.peso for t in e.pd[x])/sum(t.peso for t in e.pd[x])
def fraca(e,x): return e.niv[x]<=2 and media_dom(e,x)<.66      # nota 0 a 2, ate a faixa alta
def liberado(e,t): return all(e.ts[p].S is not None for p in t.pre) and e.licao>=t.preb
def custo(t,prof):                                              # focos que faltam
    if t.S is not None or prof=='fora': return 0
    mt,mq=(t.mt,t.mq) if prof=='completa' else (min(t.mt,EXPRESSO[0]),min(t.mq,EXPRESSO[1]))
    return arr(mt-t.teo)+max(1 if t.fix<mq else 0,arr(mq-t.fix))
def capacidade(e,d):
    """focos de conteudo entre d e o inicio da reta final"""
    ini=max(d,e.ini); reta=min(21,max(7,int(.2*(e.prova-e.ini))) if e.prova-e.ini>=28 else int(.25*(e.prova-e.ini))); C=0; s=e.ult_sim
    for k in range(ini,e.prova-reta):
        c=focos(e.cap.get(k,CAP[k%7]))
        if TIPO[k%7]=='S' and k-s>=(7 if e.prova-k<=56 else 14): c=max(0,c-CUSTO_SIM); s=k
        C+=c*(1-RESERVA_REV)
    if e.base: C-=arr(BASE_MIN_SEM)*max(0,e.prova-reta-ini)/7
    return max(0,C*(1-FOLGA))
def ajusta(e,d):
    """com data: profundidade de cada assunto ainda nao estudado. Nada disto e historico."""
    prof={t.id:'completa' for t in e.ts}
    if e.prova is None: return prof,None,None
    cap=capacidade(e,d); falta=sum(custo(t,'completa') for t in e.ts); total=falta
    valor=lambda t:t.peso*max(.10,1-dom(t))*t.reap
    cand=sorted([t for t in e.ts if t.S is None],key=lambda t:(valor(t)/max(1,custo(t,'completa')),-t.id))
    for t in cand:                                              # 1o: menos profundidade
        if falta<=cap: break
        g=custo(t,'completa')-custo(t,'expressa')
        if g>0: prof[t.id]='expressa'; falta-=g
    for t in sorted(cand,key=lambda t:(valor(t),-t.id)):        # 2o: fora
        if falta<=cap: break
        falta-=custo(t,prof[t.id]); prof[t.id]='fora'
    return prof,cap,total
def nova_volta(e,d):
    """lista de [disciplina, focos], espalhada. Pesos recalculados aqui e so aqui."""
    e.prof,_,_=ajusta(e,d); fs=fase(e,d)
    vivas=[x for x in e.pd if sum(t.peso for t in e.pd[x])>0 and atividade(e,d,x,set(),fs)]
    if not vivas: return
    # so o que ainda nao esta em revisao pede vezes; disciplina toda em revisao fica com 1
    p={x:sum(t.peso*max(.10,1-dom(t))*t.reap for t in e.pd[x] if t.S is None) for x in vivas}
    if not sum(p.values()): p={x:1 for x in vivas}
    s=sum(p.values()); cota={x:v/s for x,v in p.items()}
    V=round(min(VOLTA_MAX,max(VOLTA_MIN,VOLTA_POR_DISC*len(vivas))))
    mn={x:max(1,min(MIN_VOLTA[e.niv[x]],round(2*V*cota[x]))) if fraca(e,x) else 1 for x in vivas}   # vezes minimas
    f={x:max(mn[x],int(V*cota[x])) for x in vivas}
    for x in sorted(vivas,key=lambda x:(-(V*cota[x]-int(V*cota[x])),e.ordem[x])):
        if sum(f.values())>=V: break
        if f[x]<=V*cota[x]: f[x]+=1
    ent=[]
    for x in vivas:
        v=max(mn[x],math.ceil(f[x]/2)); ps=[f[x]//v+(j<f[x]%v) for j in range(v)]   # vez = ate 2 focos
        ent+=[((j+.5)/len(ps),e.ordem[x],x,n) for j,n in enumerate(ps)]
    e.vnum+=1; e.volta+=[[x,n,e.vnum] for _,_,x,n in sorted(ent)]
def atividade(e,d,x,usados,fs):
    """proxima atividade da disciplina: (tipo, topico, focos)"""
    tt=e.pd[x]
    ab=[t for t in tt if t.S is None and estado(t)=='estudo']
    tarde=fs=='final' and e.prova-d>5   # na reta final, só o terço mais pesado dos não vistos, até 5 dias antes
    if not ab and (fs=='normal' or tarde):
        if tarde:
            pp=sorted([t.peso for t in e.ts if estado(t)=='novo' and t.peso>0],reverse=True)
            corte=pp[(len(pp)-1)//3] if pp else 1e9
        ab=sorted([t for t in tt if estado(t)=='novo' and (tarde or e.prof[t.id]!='fora') and (not tarde or t.peso>=corte) and liberado(e,t)],key=lambda t:(-prio(t,d),t.i))[:1]
    lim=1 if faixa(media_dom(e,x))=='baixa' else 2
    for t in tt:
        if t.ref>0 and t.id not in usados: return ('teoria',t,min(lim,arr(t.ref)))
    for t in (ab if fs!='ultima' else []):
        if t.id in usados: continue
        mt,mq=metas(e,t)
        if t.teo<mt: return ('teoria',t,min(lim,arr(mt-t.teo)))
        return ('questoes',t,min(lim,max(1,arr(mq-t.fix))))
    cand=[t for t in tt if t.S is not None and t.ref<=0 and t.id not in usados]
    if cand:
        t=max(cand,key=lambda t:(prio(t,d),-t.i)); return ('questoes',t,lim)
    return None
def metas(e,t): return (min(t.mt,EXPRESSO[0]),min(t.mq,EXPRESSO[1])) if e.prof[t.id] in ('expressa','fora') else (t.mt,t.mq)
def repoe(e,d):
    """garante fila para o dia; chamada uma vez, na abertura do dia"""
    fs=fase(e,d)
    if fs!=e.fs_ant: e.volta=[]; e.fs_ant=fs                     # mudou de fase: recomeca a volta
    e.volta=[v for v in e.volta if atividade(e,d,v[0],set(),fs)]  # vez sem atividade possivel sai
    if d>=e.ini and fs!='fim' and sum(n for _,n,_ in e.volta)<9: nova_volta(e,d)
    if PROTECAO and fs!='fim' and d>=e.ini: protege(e,d)
def dias_sem(e,d,x):
    'dias de estudo previstos (nao leves, com tempo) entre o ultimo contato e hoje, sem contar hoje; falta conta'
    return sum(1 for k in range(e.ult.get(x,e.ini-1)+1,d) if TIPO[k%7]!='L' and focos(e.cap.get(k,CAP[k%7]))>0)
def protege(e,d):
    'F25: a proxima vez da disciplina fraca esquecida vai para o comeco; nao cria vez nova'
    at=sorted([x for x in e.pd if fraca(e,x) and dias_sem(e,d,x)>=PROTECAO],key=lambda x:(dias_sem(e,d,x),-e.ordem[x]))
    for x in at:                                                # a mais esquecida termina na frente
        i=next((i for i,v in enumerate(e.volta) if v[0]==x),None)
        if i is not None:
            if i>0: e.acoes_prot+=1
            e.volta.insert(0,e.volta.pop(i))
def monta(e,d):
    """dia d -> lista de (tipo, topico|None, focos). Nao altera o estado."""
    wd=d%7; fs=fase(e,d)
    if fs=='fim' or d<e.ini: return []
    C=focos(e.cap.get(d,CAP[wd])); tipo=TIPO[wd]; plano=[]
    if fs=='vespera': C//=2; tipo='L'
    if tipo=='S':
        falta=e.prova-d if e.prova else 999
        per=7 if falta<=56 else 14; cob=sum(t.peso for t in e.ts if t.S is not None)
        if d-e.ult_sim>=per and cob>=.20 and falta>=7:
            nq=NPROVA if fs!='normal' else max(30,round(NPROVA*cob/10)*10)
            m=nq*MIN_POR_Q; corr=min(m*.5,CAP[wd]-m)
            plano.append(('simulado',None,nq)); C=focos(max(0,CAP[wd]-m-corr-LONGA))
    Cd=C
    if C<=0: return plano
    if e.base and tipo!='L' and fs=='normal':
        dias=sum(1 for k in range(wd,7) if TIPO[k]!='L')
        n=min(2,math.ceil(max(0,arr(BASE_MIN_SEM)-e.base_sem.get(d//7,0))/dias),C)
        if n>0: plano.append(('base',None,n)); C-=n
    porf=max(1,FOCO//MIN_REV); vale=lambda t:t.due is not None and t.ref<=0 and (e.prova is None or t.due<e.prova)
    venc=sorted([t for t in e.ts if vale(t) and t.due<=d],
                key=lambda t:(0,t.due,t.id) if d-t.due>ATRASO_MAX else (1,-t.peso*(1-R_(d-t.rev,t.S)),t.id))
    teto=TETO_REV_FINAL if fs!='normal' else TETO_REV
    if len(venc)>ACUMULO*porf*max(1,int(Cd*teto)): teto=max(teto,TETO_REV_CHEIO)
    if tipo=='L': teto=1
    # varredura das 3 últimas semanas: quem não foi revisto nelas, ou estaria fraco na prova
    varr=[]
    if e.prova and fs!='vespera' and tipo!='L' and 3<=e.prova-d<=21:
        varr=sorted([t for t in e.ts if t.S is not None and t.ref<=0 and t.peso>0 and t not in venc and t.rev!=d
                     and (t.rev<e.prova-21 or R_(e.prova-t.rev,.7*t.S)<.9)],key=lambda t:(R_(e.prova-t.rev,.7*t.S),t.id))
    breve=sorted([t for t in e.ts if vale(t) and d<t.due<=d+2 and t.rev<d-1],key=lambda t:(t.due,t.id))
    nf=min(C,max(1,int(Cd*teto)),math.ceil((len(venc)+len(varr))/porf)); vagas=nf*porf
    # nenhuma disciplina passa de 35% das revisões do dia (45% se tem revisão atrasada); as outras esperam
    discs={t.d for t in venc+breve+varr}; pega=Counter(); rv=[]
    def cabe(t):
        if len(discs)<2: return True
        atras=any(o.d==t.d and d-o.due>ACUMULO for o in venc)
        return pega[t.d]<max(1,math.ceil(vagas*(.45 if atras else .35)))
    for lista in (venc,breve,varr):
        for t in lista:
            if len(rv)<vagas and t not in rv and cabe(t): rv.append(t); pega[t.d]+=1
    nf=min(nf,math.ceil(len(rv)/porf)) if rv else 0
    for t in rv: plano.append(('revisao',t,nf/len(rv)))
    C-=nf; usados={t.id for t in rv}
    if fs=='vespera': return plano  # o dia leve estuda conteudo no tempo que sobra
    # conteudo: anda na fila do ciclo
    fila=[v[:] for v in e.volta]; hoje=Counter(); blocos=[]; und=[]; passo=0  # 1: uma disciplina a mais; 2: sem limite de focos
    maxf=max(2,math.ceil((Cd-nf)/MAX_DISC))
    while C>0 and fila:
        ok=None
        for i,(x,n,_) in enumerate(fila):
            if x not in hoje and len(hoje)>=MAX_DISC+(passo>0): continue
            lf=99 if passo==2 else MAXF_FRACA if fraca(e,x) else maxf
            if hoje[x]>=lf: continue
            a=atividade(e,d,x,usados,fs)
            if a is None: continue
            ok=(i,x,a,min(n,a[2],C,lf-hoje[x])); break
        if not ok:
            if passo==2: break
            passo+=1; continue
        i,x,a,n=ok; blocos.append((a[0],a[1],n)); hoje[x]+=n; C-=n
        fila[i][1]-=n
        if fila[i][1]<=0: fila.pop(i)
        t=a[1]; m=n*FOCO
        if t.ref>0: usados.add(t.id)
        elif a[0]=='teoria': t.teo+=m; und.append((t,'teo',m))
        elif t.S is None:
            t.fix+=m; und.append((t,'fix',m))
            if t.fix>=metas(e,t)[1]: usados.add(t.id)
        else: usados.add(t.id)
    for t,k,m in und: setattr(t,k,getattr(t,k)-m)
    ordem=[];ant=None                                           # mantem a ordem da fila, alternando disciplinas
    while blocos:
        i=next((i for i,b in enumerate(blocos) if b[1].d!=ant),0)
        b=blocos.pop(i); ordem.append(b); ant=b[1].d
    return plano+ordem
def consome(e,x,f):
    """a vez passa quando a tarefa e concluida ou pulada"""
    for v in e.volta:
        if f<=0: break
        if v[0]==x: u=min(v[1],f); v[1]-=u; f-=u
    e.volta=[v for v in e.volta if v[1]>0]
def registra(e,d,a,n,q,auto,feito=1):
    tipo,t,f=a
    if tipo=='base': e.licao+=f; e.base_sem[d//7]=e.base_sem.get(d//7,0)+f; return
    m=f*FOCO; t.cont=d
    if tipo!='revisao': consome(e,t.d,f); e.ult[t.d]=d
    if tipo=='teoria':
        if t.ref>0:
            t.ref-=m
            if t.ref<=0: t.ref=0; t.falhas=0; t.reforcado=d; t.due=d+1
        else: t.teo+=m
        return
    if n: novo_resultado(t,n,q)
    if tipo=='questoes' and t.S is None:
        t.fix+=m
        if t.fix<metas(e,t)[1]: return
    elif tipo=='questoes': return  # em revisão, prática alimenta o domínio, não a memória
    if t.rev==d: return
    g=nota(auto,n,q); t.S,t.D=fsrs(t.S,t.D,0 if t.rev is None else d-t.rev,g); t.rev=d
    t.due=d+intervalo(t.S)
    if e.prova and e.prova>d:  # metade do tempo até a prova; quem será lembrado nela espera até 3 semanas ou a metade
        meio=max(1,(e.prova-d)//2)
        t.due=d+min(intervalo(t.S),max(21,meio) if R_(e.prova-d,.7*t.S)>=.9 else meio)
    # "errei" pesa 2; "difícil" 1, a menos que o score tenha subido; reforço no máximo a cada 14 dias
    ant=getattr(t,'ult_q',None); subiu=n>=5 and ant is not None and q>ant+.05
    rec=getattr(t,'rec',[])
    if n>=5: t.ult_q=q; rec=(rec+[q])[-3:]
    t.rec=rec
    t.falhas=t.falhas+(1 if subiu else 2) if g==1 else t.falhas+(0 if subiu else 1) if g==2 else 0
    baixo=len(rec)==3 and sum(rec)/3<.45 and rec[2]-rec[0]<=.1  # três scores baixos e sem subir
    if t.falhas>=FALHAS or baixo:
        ref=getattr(t,'reforcado',None)
        if ref is not None and d-ref<14: t.falhas=FALHAS-1
        else: t.ref=REFORCO; t.due=None; t.rec=[]; t.falhas=max(t.falhas,FALHAS)
def novo_est(edital,niveis,prova=None,base=False,ini=0):
    e=Est();e.niv=niveis;e.volta=[];e.vnum=0;e.ult={};e.acoes_prot=0;e.fs_ant='';e.licao=0;e.prof={};e.ordem={x[0]:i for i,x in enumerate(edital)};e.ts=mk(edital,niveis);e.pd=defaultdict(list)
    for t in e.ts:e.pd[t.d].append(t)
    e.pd=dict(e.pd);e.prova=prova;e.ini=ini;e.cap={};e.ult_sim=0;e.base=base;e.base_sem={};
    return e
NQ={'questoes':14,'revisao':7,'expresso':8}
def preve(e,d,n):
    e=copy.deepcopy(e); out=[]
    for k in range(d,d+n):
        repoe(e,k); p=monta(e,k);out.append(p)
        for a in p:
            if a[0]=='simulado': e.ult_sim=k;continue
            nq=int(NQ.get(a[0],0)*(a[2] if a[0]!='revisao' else 1)); registra(e,k,a,nq,dom(a[1]) if a[1] else 0,3)
    return out
# ---------- estudante simulado ----------
EDITAL=[('Portugues',25,14),('RLM/Estat',10,8),('Dir.Adm',5,11),('Economia',10,8),('C.Dados',14,10),
        ('Seguranca',7,10),('Eng.Soft',24,14),('Infra',17,11),('B.Dados',4,4),('Gestao TI',4,4)]
NIV={'Portugues':1,'RLM/Estat':1,'Dir.Adm':1,'Economia':0,'C.Dados':2,'Seguranca':2,'Eng.Soft':4,'Infra':3,'B.Dados':3,'Gestao TI':3}
def simula(dias=90,seed=1,prova=None,base=False,falha=.12,buraco=None,edital=EDITAL,niv=NIV,verb=True,pessimo=False,acoes=False,eventos={},ini=0):
    rnd=random.Random(seed); e=novo_est(edital,niv,prova,base,ini)
    if acoes:
        P=e.pd['RLM/Estat']
        for a,b in zip(P[1:4],P): a.pre=[b.id]              # cadeia 1>2>3>4
        P[4].preb=6; P[6].preb=12                             # dependem da trilha de base
        e.pd['C.Dados'][7].pre=[P[6].id]                      # entre disciplinas
    cont=Counter(); diasc=defaultdict(set); wip=0; voltas={}
    for t in e.ts: t.k=max(.02,min(.95,.10+.16*niv[t.d]+rnd.gauss(0,.12))); t.hS=None;t.hr=None
    sess=Counter();foc=Counter();tipos=Counter();diasd=defaultdict(set);back=[];notas=Counter();ult={};gap=defaultdict(int)
    util=[];jac=defaultdict(list);prev={};maxd=0;seg=0;uso=[];sims=[];semdisc=[];perdeu=False;atr=defaultdict(int);sem=defaultdict(list)
    for d in range(dias):
        if d in eventos: eventos[d](e); e.volta=[]
        repoe(e,d); plano=monta(e,d); C=focos(CAP[d%7])
        for t in e.ts:
            if t.due is not None and t.due<=d: atr[t.d]=max(atr[t.d],d-t.due)
        if not plano and prova and d>=prova: break
        plc=[a for a in plano if a[0] in('teoria','questoes','expresso')]
        assert len({a[1].d for a in plc})<=MAX_DISC
        assert sum(a[2] for a in plano if a[0]!='simulado')<=C+1e-6
        chave=Counter((a[1].d) for a in plc)
        topk=Counter((a[1].id) for a in plc)
        for h in (1,3,6):
            if (d,h) in prev and chave:
                a,b=prev[(d,h)]; u=sum((a|chave).values()); jac[h].append((sum((a&chave).values())/u, sum((b&topk).values())/max(1,sum((b|topk).values()))))
        for h in (1,3,6):
            if d%7>=h and (d,h) in prev and chave: sem[h].append(jac[h][-1])
        fut=preve(e,d,7)
        for h in (1,3,6):
            f=[a for a in fut[h] if a[0] in('teoria','questoes','expresso')]
            prev[(d+h,h)]=(Counter(a[1].d for a in f),Counter(a[1].id for a in f))
        wip=max(wip,max(sum(estado(t)=='estudo' for t in e.pd[x]) for x in e.pd)); voltas.setdefault(e.vnum,d)
        venc=sum(1 for t in e.ts if t.due is not None and t.due<=d); back.append(venc)
        if TIPO[d%7]!='L': uso.append(sum(a[2] for a in plano if a[0]=='revisao')/C); semdisc.append(len(chave))
        ses=[a for a in plano if a[0] not in('revisao','simulado','base')]
        for x,y in zip(ses,ses[1:]): seg+= x[1].d==y[1].d and x[2]==2 and y[2]==2
        if buraco and buraco[0]<=d<buraco[1]: continue
        if rnd.random()<falha and TIPO[d%7]!='L': continue
        corte=len(plano) if rnd.random()<CORTE else max(1,int(len(plano)*.6))
        for a in plano:
            if a[1] is not None and a[0]!='revisao' and estado(a[1])=='novo': assert liberado(e,a[1]),'pre-requisito pendente'
        for a in plano[:corte]:
            tipo,t,f=a
            if acoes and t is not None:
                z=rnd.random()
                if z<.08: cont['adiar']+=1; continue           # a vez nao passa
                if z<.12 and tipo!='revisao': cont['pular']+=1; consome(e,t.d,f); continue
            if tipo=='simulado':
                e.ult_sim=d;sims.append((d,f)); cob=[t for t in e.ts if t.S is not None];pw=sum(t.peso for t in cob)
                for x in e.pd:
                    inc=[t for t in cob if t.d==x]
                    for t in inc:
                        n=f*t.peso/pw;r=R_(d-t.hr,t.hS); p=.5+.5*t.k*r
                        c=min(n,max(0,n*p+rnd.gauss(0,math.sqrt(n*p*(1-p)))));novo_resultado(t,n,q_liq(c,n-c,0))
                    inc.sort(key=lambda t:dom(t))
                    if inc and sum(dom(t) for t in inc)/len(inc)<.5:
                        for t in inc[:3]:
                            if t.due is not None: t.due=min(t.due,max(d+1,t.rev+1))
                continue
            tipos[tipo]+=f
            if tipo=='base': registra(e,d,a,0,0,3);continue
            foc[t.d]+=f;sess[t.d]+=1;diasd[t.d].add(d)
            if tipo!='revisao': diasc[t.d].add(d)
            r=1 if t.hS is None else R_(d-t.hr,t.hS)
            if tipo=='teoria': t.k+=(1-t.k)*.14*f; registra(e,d,a,0,0,3);continue
            if tipo=='expresso': t.k+=(1-t.k)*.15
            n=int(NQ[tipo]*(f if tipo!='revisao' else 1)); p=.5+.5*t.k*r
            c=sum(rnd.random()<p for _ in range(n)); b=0
            q=q_liq(c,n-c,b); x=t.k*r+rnd.gauss(0,.10); auto=1 if x<.25 or pessimo else 2 if x<.45 else 3 if x<.85 else 4
            notas[nota(auto,n,q)]+=1
            t.k+=(1-t.k)*.05*max(1,f)
            hg=1 if x<.25 else 3; t.hS,_=fsrs(t.hS,5.,0 if t.hr is None else max(1,d-t.hr),hg); t.hr=d
            registra(e,d,a,n,q,auto)
    e.cont=cont;e.diasc=diasc;e.wip=wip;e.voltas=voltas;e.sims=sims;e.tipos=tipos
    if not verb: return e,foc,back,uso,jac,sem,diasd,atr
    tot=sum(foc.values()); 
    print(f'focos={tot:.0f} ({tot*25/60:.0f}h) tipos={ {k:round(v) for k,v in tipos.items()} } simulados={sims}')
    print(f'{"disc":11}{"questoes":>9}{"focos":>7}{"%":>6}{"dias":>6}{"maiorgap":>9}{"novos":>7}{"estudo":>7}{"rev":>5}{"domin":>6}{"dom":>6}{"real":>6}')
    for (x,q,_) in edital:
        g=sorted(diasd[x]);gm=max([b-a for a,b in zip([0]+g,g+[d])] or [d]);c=Counter(estado(t) for t in e.pd[x]);L=len(e.pd[x])
        print(f'{x:11}{q:9}{foc[x]:7.0f}{100*foc[x]/tot:6.1f}{len(g):6}{gm:9}{c["novo"]:7}{c["estudo"]:7}{c["revisao"]:5}{c["dominado"]:6}{sum(dom(t) for t in e.pd[x])/L:6.2f}{sum(t.k for t in e.pd[x])/L:6.2f}')
    print('revisao: uso medio do dia %.0f%%, max %.0f%%; vencidas no inicio do dia media %.1f max %d'%(100*sum(uso)/len(uso),100*max(uso),sum(back)/len(back),max(back)))
    print('notas',dict(sorted(notas.items())),' disciplinas/dia',dict(sorted(Counter(semdisc).items())),' longas seguidas',seg)
    print('maior atraso de revisao (dias):',dict(atr))
    for h in jac: print(f'estabilidade D+{h}: disciplinas {100*sum(a for a,_ in jac[h])/len(jac[h]):.0f}%  assuntos {100*sum(b for _,b in jac[h])/len(jac[h]):.0f}%'+(f'  | na mesma semana: disciplinas {100*sum(a for a,_ in sem[h])/len(sem[h]):.0f}%' if sem[h] else ''))
    return e
CEN={'normal90':dict(),'sem180':dict(dias=180),'base':dict(base=True),'prova90':dict(dias=90,prova=90),
 'prova190':dict(dias=190,prova=190),'prova20':dict(dias=20,prova=20),'acoes':dict(base=True,acoes=True),'com_e_sem':dict(dias=180,eventos={60:lambda e:setattr(e,'prova',150),100:lambda e:setattr(e,'prova',None)}),'inicio':dict(dias=60,ini=14,prova=120),'buraco':dict(buraco=(40,52)),'duas_disc':dict(edital=EDITAL[:2]),'pessimo':dict(pessimo=True)}
if __name__=='__main__':
    q=sys.argv[1] if len(sys.argv)>1 else 'todos'
    for k,v in CEN.items():
        if q in('todos',k): print('\n==',k);simula(**v)
