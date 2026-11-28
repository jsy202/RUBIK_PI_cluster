import sys,csv,json,statistics
def pct(a,p):
    a=sorted(a); k=min(len(a)-1,int(round(p/100*(len(a)-1)))); return a[k]
def load(p):
    rows=[]
    with open(p) as f:
        r=csv.reader(f); next(r)
        for x in r:
            if len(x)<7: continue
            rows.append((int(x[0]),int(x[2]),int(x[3]),int(x[4]),x[5],x[6]))
    return rows
def per_min(rows):
    out={}
    for s,ti,tf,e,_,_ in rows: out.setdefault(tf//60000,[]).append(e)
    res=[]
    for m in sorted(out):
        a=out[m]; res.append(dict(minute=m,rows=len(a),mean=round(statistics.mean(a),2),p95=pct(a,95),p99=pct(a,99),max=max(a),over33=sum(1 for v in a if v>33.3),ge100=sum(1 for v in a if v>=100)))
    return res
if __name__=="__main__":
    rows=load(sys.argv[1]); t=per_min(rows)
    print("rows",len(rows),"last_seq",rows[-1][0])
    print("min rows mean p95 p99 max over33")
    for r in t: print(r["minute"],r["rows"],r["mean"],r["p95"],r["p99"],r["max"],r["over33"],r["ge100"])
    if len(sys.argv)>2: json.dump(dict(rows=len(rows),last_seq=rows[-1][0],per_minute=t),open(sys.argv[2],'w'),indent=1)
