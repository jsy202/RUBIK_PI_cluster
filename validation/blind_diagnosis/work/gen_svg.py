import json,sys
S=json.load(open('../results/obs_seeded_long.json'))['per_minute']; F=json.load(open('../results/obs_fixed_long.json'))['per_minute']
n=max(len(S),len(F)); W,H=980,560; L,R,T,B=80,30,70,90
ymax=max(max(r['max'] for r in S),150); ymax=int((ymax//50+1)*50)
def X(m): return L+(m+0.5)*(W-L-R)/n
def Y(v): return T+(H-T-B)*(1-v/ymax)
o=[f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" font-family="sans-serif" font-size="13"><rect width="{W}" height="{H}" fill="#fff"/>',
 f'<text x="{W/2}" y="26" text-anchor="middle" font-size="17" font-weight="bold">분당 최대 지연(ms)과 100 ms 이상 끊김 횟수: 수정 전(seeded) vs 수정 후(fixed), 동일 가속 입력(2 ms 간격, 70만 샘플)</text>',
 f'<text x="{W/2}" y="46" text-anchor="middle" fill="#555">가속 실행(분 단위는 실측 경과 시간). 점 위 숫자 = 그 분의 100 ms 이상 프레임 수</text>']
for v in range(0,ymax+1,50):
    o.append(f'<line x1="{L}" x2="{W-R}" y1="{Y(v)}" y2="{Y(v)}" stroke="#eee"/><text x="{L-8}" y="{Y(v)+4}" text-anchor="end">{v}</text>')
for m in range(0,n,2): o.append(f'<text x="{X(m)}" y="{H-B+18}" text-anchor="middle">{m}</text>')
o.append(f'<text x="{W/2}" y="{H-B+40}" text-anchor="middle">경과 시간(분)</text><text x="22" y="{H/2}" transform="rotate(-90 22 {H/2})" text-anchor="middle">분당 최대 지연 (ms)</text>')
for v,c,l in((33.3,'#d97706','33.3 ms 엔지니어링 예산'),(100,'#dc2626','100 ms 사람이 느끼는 끊김(경험칙 가정)')):
    o.append(f'<line x1="{L}" x2="{W-R}" y1="{Y(v)}" y2="{Y(v)}" stroke="{c}" stroke-dasharray="7 5" stroke-width="1.5"/><text x="{W-R-4}" y="{Y(v)-5}" text-anchor="end" fill="{c}">{l}</text>')
for data,c,l in((S,'#1d4ed8','수정 전 (seeded)'),(F,'#059669','수정 후 (fixed)')):
    pts=' '.join(f'{X(r["minute"]):.1f},{Y(r["max"]):.1f}' for r in data)
    o.append(f'<polyline points="{pts}" fill="none" stroke="{c}" stroke-width="2.5"/>')
    for r in data:
        o.append(f'<circle cx="{X(r["minute"]):.1f}" cy="{Y(r["max"]):.1f}" r="3.5" fill="{c}"/>')
        if r['ge100']>0 or c=='#1d4ed8' and r['minute']%4==0:
            o.append(f'<text x="{X(r["minute"]):.1f}" y="{Y(r["max"])-9:.1f}" text-anchor="middle" fill="{c}" font-weight="bold">{r["ge100"]}</text>')
o.append(f'<rect x="{L+10}" y="{T+4}" width="190" height="52" fill="#fff" stroke="#ccc"/><line x1="{L+18}" x2="{L+46}" y1="{T+20}" y2="{T+20}" stroke="#1d4ed8" stroke-width="3"/><text x="{L+52}" y="{T+24}">수정 전 (seeded)</text><line x1="{L+18}" x2="{L+46}" y1="{T+40}" y2="{T+40}" stroke="#059669" stroke-width="3"/><text x="{L+52}" y="{T+44}">수정 후 (fixed)</text>')
o.append('</svg>')
open('../results/timeline.svg','w').write('\n'.join(o))
