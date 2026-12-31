import json,subprocess,sys
subprocess.run([sys.executable,'suite/phased.py','--stm32','all','--filter','*-6pwm*','--plan','12','--plan-out','/tmp/plan.json'],check=True,stdout=subprocess.DEVNULL)
print(json.dumps([{'n':'%d'%k,'arg':m} for k,m in enumerate(json.load(open('/tmp/plan.json'))['machines'])]+[{'n':'old','arg':''}]))
