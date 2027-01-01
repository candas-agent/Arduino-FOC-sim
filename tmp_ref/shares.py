import json,subprocess,sys,collections
def out(*a):
    r=subprocess.run([sys.executable]+list(a),capture_output=True,text=True)
    if r.returncode: sys.exit(r.stderr[-3000:])
    return r.stdout
sh=[]
for n,opts,k in (('p',[],26),('l',['--low-side'],12),('s',['--special'],18),('m',['--stm32','all,espressif'],24)):
    out('suite/phased.py',*opts,'--plan',str(k),'--plan-out','/tmp/plan.json')
    for i,m in enumerate(json.load(open('/tmp/plan.json'))['machines']): sh.append({'n':'%s%d'%(n,i),'opts':' '.join(opts),'arg':m})
c=collections.Counter(tuple(l.split()[0].split('/')[:2]) if l.startswith('fuzz') else (l.split()[0].split('/')[0],) for l in out('suite/run_suite.py','--series','full','--list').splitlines() if l.strip() and '/' in l.split()[0])
b=[[0,[]] for _ in range(14)]
for u,n in sorted(c.items(),key=lambda x:-x[1]):
    x=min(b,key=lambda x:x[0]); x[0]+=n; x[1].append('/'.join(u)+'/*')
for k,x in enumerate(b): sh.append({'n':'e%d'%k,'opts':'','arg':','.join(x[1])})
print(json.dumps(sh))
