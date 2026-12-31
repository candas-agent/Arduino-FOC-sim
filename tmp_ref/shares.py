import json,subprocess,sys
subprocess.run([sys.executable,'suite/phased.py','--special','--plan','10','--plan-out','/tmp/plan.json'],check=True,stdout=subprocess.DEVNULL)
print(json.dumps([{'n':'v%d-%d'%(v,k),'arg':m,'v':o} for v,o in enumerate(('--inertia 1.0013 --start-us 13','--inertia 0.9989 --start-us 32')) for k,m in enumerate(json.load(open('/tmp/plan.json'))['machines'])]))
