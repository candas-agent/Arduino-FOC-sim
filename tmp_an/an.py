import json,os,subprocess,sys,glob,collections,re
R="repos/candas-agent/arduino-foc-sim"; RUN=sys.argv[1]
def gh(*a,**k): return subprocess.run(["gh","api",*a],check=True,capture_output=True,**k).stdout
arts={}
for p in range(1,20):
    x=json.loads(gh(f"{R}/actions/runs/{RUN}/artifacts?per_page=100&page={p}"))["artifacts"]
    for a in x: arts[a["name"]]=a["id"]
    if len(x)<100: break
def get(name,d):
    if name not in arts: return
    os.makedirs(d,exist_ok=True); z=d+"/a.zip"
    open(z,"wb").write(gh(f"{R}/actions/artifacts/{arts[name]}/zip")); subprocess.run(["unzip","-q","-o",z,"*.json","-d",d]); os.remove(z)
def soft(c): return c.get("kind")=="reference" and "value" in c and c.get("ref") is not None
def over(c):
    try: return (c["value"]-c["ref"])/max(1e-9,abs(c["limit"]-c["ref"])) # 1 = at the limit
    except Exception: return None
prs=sorted(int(n.split("-")[1]) for n in arts if n.startswith("report-"))
from concurrent.futures import ThreadPoolExecutor
def one(n):
    d=f"an/{n}"; get(f"report-{n}",d)
    for a in arts:
        if re.match(rf"(phased|low_side|stm32)-{n}-\d+$",a): get(a,f"{d}/parts/{a}")
    res=json.load(open(glob.glob(f"{d}/**/result.json",recursive=True)[0]))
    V={}
    for f in glob.glob(f"{d}/**/examples/results.json",recursive=True): V["examples"]=json.load(open(f))["verdicts"]
    for s in("phased","low_side","stm32"):
        V[s]={}
        for f in glob.glob(f"{d}/parts/{s}-*/*.json"):
            for r in json.load(open(f))["runs"]:
                if "verdict" in r: V[s][r["run"]["id"]]=r["verdict"]
    out=[]
    for s,r in res.items():
        if not r: continue
        for i,b in r["breaks"].items():
            v=(V.get(s) or {}).get(i)
            if s=="targeted": out.append([s,i,"hard",b["why"][:110]]); continue
            if not v: out.append([s,i,"?",b["why"][:110]]); continue
            bad=[c for c in v["checks"] if not c["ok"]]
            if not bad or any(not soft(c) for c in bad) or v.get("no_build"): out.append([s,i,"hard",b["why"][:110]])
            else:
                o=max((over(c) or 0) for c in bad); out.append([s,i,"soft",round(o,2),bad[0]["name"][:60],bad[0]["value"],bad[0]["ref"]])
    return n,out
with ThreadPoolExecutor(6) as ex: L=list(ex.map(one,prs))
for n,o in L:
    c=collections.Counter((x[0],x[2]) for x in o)
    if o: print("@@T",n,json.dumps({"%s/%s"%k:v for k,v in sorted(c.items())}))
for n,o in L:
    h=[x for x in o if x[2]!="soft"]; s=sorted((x for x in o if x[2]=="soft"),key=lambda x:-x[3])
    if o: print("@@D",n,json.dumps({"hard":h[:6],"soft":s[:6],"overs":sorted((x[3] for x in s),reverse=True)[:60]}))
