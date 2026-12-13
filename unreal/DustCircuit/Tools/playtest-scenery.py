"""Drive into a real trunk and boulder on each cooked map and check for tunnelling."""
import argparse
from hashlib import sha256
from concurrent.futures import ThreadPoolExecutor
import importlib.util
import json
from pathlib import Path
import subprocess
from uuid import uuid4

from PIL import Image

spec=importlib.util.spec_from_file_location('matrix',Path(__file__).with_name('playtest-matrix.py'))
matrix=importlib.util.module_from_spec(spec)
spec.loader.exec_module(matrix)

def run(arena,exe,out,fixed_hz=None):
    name=f'Scenery-{arena}-{uuid4().hex[:8]}'
    profile=matrix.PROJECT/'Saved/QAProfiles'/name
    profile.mkdir(parents=True)
    if fixed_hz:
        ini=profile/'Saved/Config/Windows/Engine.ini'
        ini.parent.mkdir(parents=True,exist_ok=True)
        ini.write_text(f'[/Script/Engine.Engine]\nbUseFixedFrameRate=True\nFixedFrameRate={fixed_hz}\n',encoding='utf8')
    evidence=profile/'Saved/Playtests'/name
    with matrix.rendering_slot():
        subprocess.run([str(exe),'-CircuitSceneryCheck',f'-CircuitPlaytest={name}','-CircuitTestFormat=1',
                        f'-CircuitArena={arena}','-CircuitSeed=7163','-d3d12','-unattended','-RenderOffScreen',
                        '-windowed','-ForceRes','-ResX=1280','-ResY=720','-NoSplash','-NoVSync',
                        f'-UserDir={profile.as_posix()}/'],cwd=exe.parent,check=True,timeout=140)
    report=json.loads((evidence/'scenery.json').read_text(encoding='utf8'))
    rows=report['impacts']
    for row in rows:
        source=evidence/(row['type']+'.png')
        if source.is_file():
            with Image.open(source) as im:
                im.thumbnail((960,540))
                im.convert('RGB').save(out/(arena+'-'+row['type']+'.jpg'),quality=90)
        row['passed']=bool(row['clearApproach'] and row['matchingCue'] and row['contacts']>0 and row['closingKmh']>40 and
                           row['minCentreToFaceCm']>0 and row['hullLoss']>0 and source.is_file())
    report['passed']=[r['type'] for r in rows]==['tree','rock'] and all(r['passed'] for r in rows)
    report['arena']=arena
    report['requestedFixedHz']=fixed_hz
    print(arena,rows,flush=True)
    (out/(arena+'.json')).write_text(json.dumps(report,indent=2),encoding='utf8')
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--workers',type=int,choices=(1,2,3,4),default=2)
    parser.add_argument('--fixed-hz',type=int,choices=(30,60,120),help='Set a repeatable simulation step in the private profile')
    parser.add_argument('--arena',nargs='+',choices=matrix.DISTRICTS,default=matrix.DISTRICTS)
    args=parser.parse_args()
    exe=args.exe.resolve(strict=True)
    args.output.mkdir(parents=True,exist_ok=True)
    with ThreadPoolExecutor(max_workers=args.workers) as workers:
        reports=list(workers.map(lambda a:run(a,exe,args.output,args.fixed_hz),args.arena))
    if exe.parent.name=='Win64':
        # Development tests may point directly at the Unreal binary.
        signature=sha256(exe.read_bytes()).hexdigest()
    else:
        signature=matrix.build_signature(exe)
    suite={'build':signature,'results':{r['arena']:r['passed'] for r in reports}}
    (args.output/'suite.json').write_text(json.dumps(suite,indent=2),encoding='utf8')
    print(suite,flush=True)
    raise SystemExit(0 if all(suite['results'].values()) else 1)
