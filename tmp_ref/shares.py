import json,subprocess,sys
subprocess.run([sys.executable,'suite/phased.py','--special','--filter','faults/*-openloop-*','--plan','5','--plan-out','/tmp/plan.json'],check=True,stdout=subprocess.DEVNULL)
print(json.dumps([{'n':'s%d'%k,'arg':m} for k,m in enumerate(json.load(open('/tmp/plan.json'))['machines'])]))
