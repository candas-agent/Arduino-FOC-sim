import json,base64,lzma
r=json.load(open("results/results.json")); 
d={"v":{i:[v["status"],v.get("note"),[c for c in v["checks"] if not c["ok"]]] for i,v in r["verdicts"].items()},"m":{i:{k:x["values"] for k,x in a["measures"].items()} for i,a in r["results"].items()}}
b=base64.b64encode(lzma.compress(json.dumps(d).encode())).decode()
for i in range(0,len(b),4000): print("STUDY",b[i:i+4000])
