"""Intersect fitted tire vertices with the measured road plane from a running game."""
from pathlib import Path
import argparse,json,re,gzip
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("log",type=Path)
p.add_argument("mesh_buffers",type=Path)
p.add_argument("report",type=Path)
args=p.parse_args()
pattern=r"TRANSIT_TIRE stage=(\w+) mesh=(\w+) centreAbove=([\d.-]+) nx=([\d.-]+) ny=([\d.-]+) nz=([\d.-]+) contact=(\d) simulationZ=([\d.-]+) groundZ=([\d.-]+)"
rows=[]
for stage,name,h,x,y,z,contact,sim_z,ground_z in re.findall(pattern,args.log.read_text(encoding="utf8",errors="replace")):
    with gzip.open(args.mesh_buffers/(name+".json.gz"),"rt") as f:
        sections=json.load(f)
    h,x,y,z=map(float,(h,x,y,z))
    signed=min(h+a*x+b*y+c*z for sec in sections.values() for a,b,c in sec["pos"])
    rows.append({"stage":stage,"wheel":name,"signedContactGapCm":round(signed,2),
                 "chaosContact":bool(int(contact)),"simulationContactZCm":float(sim_z),"renderSurfaceZCm":float(ground_z)})
assert len(rows)==8,len(rows)
args.report.parent.mkdir(parents=True,exist_ok=True)
args.report.write_text(json.dumps(rows,indent=2)+"\n")
print(json.dumps(rows))
