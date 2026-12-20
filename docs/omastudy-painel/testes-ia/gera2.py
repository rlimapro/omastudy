import json,os
S={"type":"string"};I={"type":"integer"};N={"type":"number"}
def nul(t): return {"type":{"boolean":"boolean","integer":"integer"}.get(t,"string")}
def obj(**p): return {"type":"object","additionalProperties":False,"required":list(p),"properties":p}
def arr(x): return {"type":"array","items":x}
def enum(*v): return {"type":"string","enum":list(v)}
def fato(t): return obj(valor=S,pagina=I,trecho=S)
P={}
P['triagem']=obj(paginas=arr(obj(pagina=I,motivo=enum("cargo","quadro_de_provas","pontuacao","data","conteudo_basico","conteudo_especifico","outro"))))
P['edital']=obj(
 situacao=enum("ok","cargo_ambiguo","cargo_nao_encontrado","nao_e_edital"),
 cargos_candidatos=arr(obj(nome=S,pagina=I,trecho=S)),
 idioma=enum("pt-BR","en","outro"),
 orgao=fato("string"),banca=fato("string"),numero_edital=fato("string"),cargo=fato("string"),
 data_prova=obj(valor={"type":"string","description":"AAAA-MM-DD da prova objetiva"},certeza=enum("confirmada","provavel","nao_informada"),pagina=nul("integer"),trecho=nul("string")),
 duracao_objetivas=fato("string"),
 provas=arr(obj(id=S,nome=S,tipo=enum("objetiva","discursiva","outra"),
  formato=obj(valor=enum("certo_errado","multipla_escolha","nao_informado"),pagina=I,trecho=S),alternativas=fato("integer"),questoes=fato("integer"),
  pontos_por_acerto=fato("number"),pontos_por_erro=fato("number"),pontos_por_branco=fato("number"),minimo_pontos=fato("number"))),
 minimo_conjunto_pontos=fato("number"),
 disciplinas=arr(obj(nome=S,pagina=I,trecho=S,prova_id=nul("string"),cobrada_em=enum("objetiva","discursiva","ambas"),
  questoes=fato("integer"),peso=fato("number"),
  itens=arr(obj(numero=nul("string"),nivel=I,trecho=S,pagina=I)))),
 avisos=arr(obj(texto=S,pagina=nul("integer"),trecho=nul("string"))))
P['retificacao']=obj(tipo=enum("edital_completo","somente_alteracoes","nao_relacionado"),
 alteracoes=arr(obj(operacao=enum("alterar","incluir","excluir"),
  alvo=enum("plano","prova","disciplina","item","outro"),
  alvo_id={"type":"string","description":"id recebido em PLANO_ATUAL"},
  campo={"type":"string","description":"nome do campo em PLANO_ATUAL; vazio ao incluir ou excluir"},valor_antigo=S,valor_novo=nul("string"),trecho=S,pagina=I)))
P['equivalencias']=obj(itens=arr(obj(item_id=S,
 ligacoes=arr(obj(decisao=enum("existente","novo","duvida"),assunto_id=nul("string"),candidatos=arr(S),
  nome_novo=nul("string"),disciplina_nova=nul("string"),tamanho=enum("curto","normal","longo"),exige_norma={"type":"boolean"},motivo=S)))))
P['fontes']=obj(fontes=arr(obj(titulo=S,url=S,orgao=S,motivo=S)))
P['material']=obj(situacao=enum("ok","fonte_insuficiente"),titulo=S,
 blocos=arr(obj(id=S,secao=enum("objetivos","explicacao","exemplos","pegadinhas","resumo"),
  tipo=enum("titulo","paragrafo","lista","codigo","tabela","formula"),
  texto={"type":"string","description":"Markdown; em formula, LaTeX; em tabela, tabela Markdown"},
  linguagem=nul("string"),natureza=enum("afirmacao","didatico"),
  citacoes=arr(obj(fonte_id=S,trecho=S)))),
 perguntas=arr(obj(id=S,pergunta=S,resposta=S,bloco_ids=arr(S))),
 lacunas=arr(S))
P['bloco']=obj(situacao=enum("corrigido","mantido","fonte_insuficiente"),explicacao=S,bloco=arr(P['material']["properties"]["blocos"]["items"]))
P['explicacao']=obj(resposta=S,citacoes=arr(obj(fonte_id=S,trecho=S)),sem_fonte={"type":"boolean"})
P['flashcards']=obj(cartoes=arr(obj(frente=S,verso=S,bloco_id=S)))
P['resumo']=obj(markdown=S,bloco_ids=arr(S))
for k,v in P.items(): json.dump(v,open(f'../esquemas/{k}.json','w'),ensure_ascii=False,indent=2)
