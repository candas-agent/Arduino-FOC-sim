import json,subprocess,sys
sh=[]
for b in "f103 f446 f746 g431 h723 l476".split():
    subprocess.run([sys.executable,'suite/phased.py','--stm32',b,'--plan','3','--plan-out','/tmp/p.json'],check=True,capture_output=True)
    for k,m in enumerate(json.load(open('/tmp/p.json'))['machines']): sh.append({'n':'%s-%d'%(b,k),'b':b,'arg':m})
print(json.dumps(sh))
