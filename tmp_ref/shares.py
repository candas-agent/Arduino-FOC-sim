import json,subprocess,sys,collections
sys.path.insert(0,'suite'); import split
out=lambda *a: subprocess.run([sys.executable]+list(a),capture_output=True,text=True,check=True).stdout
sh=[]
out('suite/phased.py','--plan','30','--plan-out','/tmp/plan.json')
for k,m in enumerate(json.load(open('/tmp/plan.json'))['machines']): sh.append({'n':'p%d'%k,'suite':'phased','arg':m})
out('suite/phased.py','--low-side','--plan','14','--plan-out','/tmp/plan2.json')
for k,m in enumerate(json.load(open('/tmp/plan2.json'))['machines']): sh.append({'n':'l%d'%k,'suite':'low','arg':m})
c=collections.Counter(tuple(l.split()[0].split('/')[:2]) if l.startswith('fuzz') else (l.split()[0].split('/')[0],) for l in out('suite/run_suite.py','--series','full','--list').splitlines() if '/' in l.split()[0])
b=[[0,[]] for _ in range(14)]
for u,n in sorted(c.items(),key=lambda x:-x[1]):
    x=min(b,key=lambda x:x[0]); x[0]+=n; x[1].append('/'.join(u)+'/*')
for k,x in enumerate(b): sh.append({'n':'e%d'%k,'suite':'examples','arg':','.join(x[1])})
print(json.dumps(sh))
