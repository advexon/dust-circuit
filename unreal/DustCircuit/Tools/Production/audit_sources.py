"""Validate game sources, asset bindings and release metadata without running editor scripts."""
from collections import Counter
from hashlib import sha256
import argparse
import json
from pathlib import Path
import re
import subprocess

PROJECT = Path(__file__).resolve().parents[2]
GAME = PROJECT.parents[1]
SUFFIXES = {".h", ".cpp", ".inl", ".cs", ".py", ".js", ".mjs", ".html", ".css", ".ini", ".ps1", ".cmd", ".rc"}
DISTRICTS = ("CinderBasin","WhiteoutRelay","TidebreakPort","EmberCaldera","Terrain001","Terrain002","OsmicRally","SmallCircuit")
CHARTS = ("cinder","relay","port","caldera", *DISTRICTS[4:])


def validate_syntax(files, sources):
    javascript = {}
    shell = []
    for path in files:
        if path.suffix == ".py":
            compile(sources[path], str(path), "exec")
        if path.suffix in (".js", ".mjs"):
            javascript[path.relative_to(GAME).as_posix()] = sources[path]
        if path.suffix == ".ps1":
            shell.append(str(path))
    # Parse JS modules without executing their filesystem or browser entry points.
    subprocess.run(["node", "--experimental-vm-modules", "--no-warnings", "-e",
                    """const vm=require("node:vm"),files=JSON.parse(require("node:fs").readFileSync(0,"utf8"));
                       for (const [path,source] of Object.entries(files))
                           new vm.SourceTextModule(source,{identifier:path});"""],
                   input=json.dumps(javascript).encode("utf-8"), check=True)
    if shell:
        subprocess.run(["powershell.exe", "-NoProfile", "-NonInteractive", "-Command",
                        """$ErrorActionPreference='Stop'
                           $files=[Console]::In.ReadToEnd() | ConvertFrom-Json
                           foreach($path in $files) {
                             $tokens=$null
                             $errors=$null
                             [void][Management.Automation.Language.Parser]::ParseFile($path,[ref]$tokens,[ref]$errors)
                             if ($errors.Count) { throw "$path $errors" }
                           }"""],input=json.dumps(shell).encode("ascii"),check=True)
    return {"python":sum(p.suffix==".py" for p in files),"javascript":len(javascript),"powershell":len(shell)}


def native_assets(sources):
    game_code = {p.name:txt for p,txt in sources.items() if PROJECT/"Source" in p.parents and p.suffix in (".h",".cpp",".inl")}
    native = "\n".join(game_code.values())
    references = set(re.findall(r'"(/Game/[^"\n]+)"', native))
    literal = {s.split(".")[0] for s in references if "%" not in s and not s.endswith(("/", "_"))}
    expected = {f"/Game/DustCircuit/Districts/Royale/{d}" for d in DISTRICTS}
    cfg = sources[PROJECT/"Config/DefaultGame.ini"]
    assert set(re.findall(r'MapsToCook=\(FilePath="([^"]+)"', cfg)) == expected, "Check district cook list"
    dynamic = {f"/Game/DustCircuit/Navigation/{kind}_{key}" for key in CHARTS for kind in ("Briefing","Atlas","Overview")}
    dynamic.update(f"/Game/DustCircuit/Art/T_GaragePortrait_{i}" for i in range(1,5))
    dynamic.update(f"/Game/DustCircuit/Grid/SM_Plate{i:02d}" for i in (7,12,19,24,31,38,46,53,64,72))
    dynamic.update(f"/Game/DustCircuit/Liveries/MI_Livery_{paint}{panel}"
                   for paint in ("Foundry","Breakwater","Alpine","NightSignal") for panel in ("","_Side","_Hood"))
    for group, source in (("DrivingAudio","CircuitDriveAudio.cpp"),("Soundscape","CircuitSoundscape.cpp")):
        for label in re.findall(r'TEXT\("(S_\w+)"\)', game_code[source]):
            dynamic.add(f"/Game/DustCircuit/{group}/{label}")
    paths = {p.as_posix().lower() for p in (PROJECT/"Content").rglob("*") if p.suffix in (".umap",".uasset")}
    missing = []
    for key in sorted(literal | dynamic | expected):
        suffix = ".umap" if key in expected else ".uasset"
        path = PROJECT / "Content" / (key.removeprefix("/Game/") + suffix)
        if path.as_posix().lower() not in paths:
            missing.append(key)
        elif path.stat().st_size < 256:
            missing.append(key + " (small file or unresolved LFS pointer)")
    assert not missing, missing
    return {"nativeModuleFiles":len(game_code),"literalBindings":len(literal),"dynamicBindings":len(dynamic),
            "districts":len(expected),"uniqueBindings":len(literal | dynamic | expected),"unresolved":missing}


def audit():
    folders=[PROJECT/"Source",PROJECT/"Config",PROJECT/"Tools",GAME/"src",GAME/"tests",GAME/"scripts"]
    files = sorted(p for folder in folders for p in folder.rglob("*") if p.is_file() and p.suffix in SUFFIXES)
    sources={p:p.read_text(encoding="utf-8-sig") for p in files}
    syntax=validate_syntax(files,sources)
    version=re.search(r"^ProjectVersion=([0-9.]+)$",sources[PROJECT/"Config/DefaultGame.ini"],re.M)[1]
    rc=sources[PROJECT/"Tools/WindowsLauncher/Launcher.rc"]
    assert f'VALUE "ProductVersion", "{version}"' in rc
    assert f'PRODUCTVERSION {version.replace(".",",")},0' in rc
    assert version in (PROJECT/"Tools/WINDOWS-QUICKSTART.txt").read_text(encoding="utf-8")
    fingerprints={p.relative_to(GAME).as_posix():sha256(text.encode("utf-8")).hexdigest() for p,text in sources.items()}
    return {"version":version,"files":len(files),"extensions":dict(sorted(Counter(p.suffix for p in files).items())),
            "syntax":syntax, **native_assets(sources),"normalizedUtf8Hashes":fingerprints}


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output",type=Path)
    args=parser.parse_args()
    data=audit()
    args.output.parent.mkdir(exist_ok=True,parents=True)
    args.output.write_text(json.dumps(data,indent=2)+"\n",encoding="utf-8")
    print({k:v for k,v in data.items() if k!="normalizedUtf8Hashes"})
