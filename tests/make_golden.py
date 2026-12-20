"""Writes tests/data/golden.txt: what the simulation that validated the rules
(omastudy-painel/trilha_sim.py) plans and records day by day, with no chance
involved, for the C++ planner to reproduce. python3 tests/make_golden.py <painel>"""
import sys
sys.path.insert(0, sys.argv[1])
import trilha_sim as S
S.TIPO[5] = 'N'  # no mock exams yet: Saturday is an ordinary day
BASE = 2461400 - 2461400 % 7
def run(name, days, exam, out):
    e = S.novo_est(S.EDITAL, S.NIV, exam)
    print(f'case {name} {days} {BASE + exam if exam else 0}', file=out)
    for d in range(days):
        S.repoe(e, d)
        plan = S.monta(e, d)
        print('day', d, ' '.join(f"{a[0][0]}:{a[1].id}:{a[2] if a[0] != 'revisao' else 0}" for a in plan), file=out)
        if d % 9 == 4: continue               # a missed day
        for i, a in enumerate(plan):
            kind, t, f = a
            n = {'teoria': 0, 'questoes': 14 * f, 'revisao': 7}[kind]
            wrong = (t.id * 7 + d * 3 + i) % (n // 2 + 1) if n else 0
            own = 1 + (t.id + d) % 4
            S.registra(e, d, a, n, S.q_liq(n - wrong, wrong, 0), own)
    for t in e.ts:
        print('topic', t.id, f'{S.dom(t):.9f}', f'{t.S or 0:.9f}', (t.due or 0) and BASE + t.due, t.teo, t.fix, t.ref, file=out)
with open(sys.argv[0].rsplit('/', 1)[0] + '/data/golden.txt', 'w') as out:
    run('open', 150, None, out); run('exam', 100, 100, out)
