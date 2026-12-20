import sys,re,unicodedata
raw=open(sys.argv[1],encoding='utf8').read().split('\f')
if raw and not raw[-1].strip(): raw.pop()
def norm(s):
    s=unicodedata.normalize('NFKC',s).translate({0x2013:45,0x2014:45,0x2010:45,0x2212:45,0x201c:34,0x201d:34,0x2018:39,0x2019:39,0xad:None})
    return s
txt='';pag=[]
for n,p in enumerate(raw,1):
    L=[l for l in p.split('\n')]
    while L and not L[-1].strip(): L.pop()
    if L and L[-1].strip()==str(n): L.pop()     # rodapé
    for c in norm('\n'.join(L)+'\n'): txt+=c; pag.append(n)
# comparação sem espaço e sem hífen; caixa preservada fora
def chave(s): return re.sub(r'[\s\-]+','',s).casefold()
idx=[i for i,c in enumerate(txt) if not re.match(r'[\s\-]',c) for _ in c.casefold()]
K=chave(txt); assert len(K)==len(idx)
def acha(t):
    k=chave(norm(t)); r=[];i=K.find(k)
    while i>=0 and k: r.append((idx[i],idx[i+len(k)-1]+1)); i=K.find(k,i+1)
    return [(pag[a],pag[b-1],a,b) for a,b in r]
casos=["6.3 Reorganização da estrutura de orações e de períodos do texto.","CIÊNCIA DE DADOS (14)","10.3.1 Proposições simples e compostas.","pós-graduação em nível de especialização","Semi Supervisionado, Por Reforço","6.3 Reorganização das estruturas de orações","Cargo 1: Analista - Área 1 Tecnologia da Informação","Conhecimentos Específicos","0,50 ponto negativo, caso a resposta do candidato esteja em discordância"]
print('chars',sum(map(len,raw)),'paginas',len(raw))
for c in casos: print([x[:2] for x in acha(c)][:4],c)
a=txt.index('CIÊNCIA DE DADOS (14)'); b=txt.index('CARGO 2: ANALISTA - ÁREA 2')
def itens(a,b):
    bloco=' '.join(txt[a:b].split())
    out=[]
    for m in re.finditer(r'([A-ZÀ-Ú ]{6,}) \((\d+)\): (.*?)(?=(?:[A-ZÀ-Ú ]{6,}) \(\d+\): |$)',bloco):
        ps=re.split(r'(?<=[.;:]) (?=\d{1,2}(?:\.\d+)* [A-ZÀ-Ú])',m[3]); out+= [(m[1].strip(),int(m[2]),p) for p in ps]
    return out
I=itens(a,b); from collections import Counter
print('TI',len(I),Counter(x[0] for x in I))
a0=txt.index('LÍNGUA PORTUGUESA (25)'); b0=txt.index('ATUALIDADES (SOMENTE'); I0=itens(a0,b0); print('básicos',len(I0),Counter(x[0] for x in I0))
print('localizados', sum(bool(acha(x[2])) for x in I+I0),'de',len(I+I0), 'ambíguos',[x[2] for x in I+I0 if len(acha(x[2]))>1])
# cobertura: remove 1 item e vê a lacuna
def lacunas(itens,a,b):
    S=sorted(next(((p,q) for _,_,p,q in acha(x[2]) if a<=p<b),(a,a)) for x in itens); g=[];f=a
    for p,q in S:
        if len(chave(txt[f:p]))>3: g.append(' '.join(txt[f:p].split()))
        f=max(f,q)
    if len(chave(txt[f:b]))>3: g.append(txt[f:b])
    return g
print('lacunas normais',lacunas(I,a,b)); print('sem SSO',lacunas([x for x in I if 'Incidentes' not in x[2]],a,b))
m=[i for i,p in enumerate(raw,1) if re.search(r'(?i)prova.{0,12}objetiva',p) and i>=36]; print(m); print(raw[36][:1700])
