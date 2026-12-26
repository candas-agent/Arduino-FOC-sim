import json,subprocess,sys
subprocess.run([sys.executable,'suite/phased.py','--low-side','--plan','20','--plan-out','/tmp/plan.json'],check=True,stdout=sys.stderr)
print(json.dumps([{'n':'p%d'%k,'arg':m} for k,m in enumerate(json.load(open('/tmp/plan.json'))['machines'])]))
