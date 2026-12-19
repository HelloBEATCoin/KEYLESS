import csv
from statistics import median
rows=list(csv.DictReader(open('reports/detail.csv')))
assert len(rows)==240
with open('reports/comparison.csv','w') as f:
 w=csv.writer(f)
 w.writerow(['model','trigger','reference','overlap_wins','voice_wins','mix_wins','joint_wins','typing_wins'])
 for i in range(0,240,40):
    d=rows[i+20:i+40]
    for j in (0,):
        b=rows[i+j:i+j+20]
        assert all((r['pair'],r['snr'])==(v['pair'],v['snr']) for r,v in zip(b,d))
        w.writerow([b[0]['model'],b[0]['trigger'],b[0]['phase']]+[sum(float(r[key])<float(v[key]) for r,v in zip(b,d)) for key in ['overlap','voice','mix','joint','typing']])
for p in ['06-A','06-B']:
 d=[float(r['overlap']) for r in rows if r['phase']==p]
 print(p,min(d),median(d),max(d),sum(v>=10 for v in d))
for snr in [-5,0,5,10]:
 print(snr, [round(median(float(r['overlap']) for r in rows if r['model']=='Quality' and r['trigger']=='Sync' and r['phase']==p and int(r['snr'])==snr),3) for p in ['06-A','06-B']])
