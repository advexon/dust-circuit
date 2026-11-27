"""Record an actual Windows game viewport and the Unreal master submix in an isolated local profile."""
import argparse
import csv
import hashlib
import json
import re
from pathlib import Path
import subprocess
import uuid
import wave

import imageio_ffmpeg
import numpy as np
from PIL import Image

PROJECT = Path(__file__).resolve().parents[1]
GAME = PROJECT.parents[1]
RACE_ARENAS = {"cinder":"CinderBasin","relay":"WhiteoutRelay","granite":"Terrain001","armory":"CinderBasin"}
TAKES = {"menu": 4., "cinder": 7., "relay": 8., "granite": 16., "armory": 8.5, "transit": 32.}


def listen(path):
    # UE 5.5 sometimes writes the 16-bit sample width into the block-alignment field of a stereo RIFF.
    # Preserve every interleaved PCM sample and repack the container with its actual channel count.
    with wave.open(str(path),"rb") as source:
        channels, width, rate, frames, _, _ = source.getparams()
        assert width==2, "Expected an Unreal 16-bit PCM master"
        raw=source.readframes(frames)
    assert len(raw)==frames*channels*width
    with wave.open(str(path.with_name("master-encoder.wav")),"wb") as dest:
        dest.setnchannels(channels);dest.setsampwidth(width);dest.setframerate(rate);dest.writeframes(raw)
    x = np.frombuffer(raw,dtype="<i2").astype(np.float64).reshape(-1,channels)/32768.
    assert len(x) / rate > 2 and channels in (1,2,4,6,8), (path, x.shape, rate)
    peak = float(np.max(np.abs(x)))
    rms = float(np.sqrt(np.mean(x*x)))
    return {"sampleRate": rate, "channels": channels, "duration": round(len(x)/rate,3),
            "peakDbfs": round(20*np.log10(max(peak,1e-12)),2), "rmsDbfs": round(20*np.log10(max(rms,1e-12)),2)}


def convert(folder, out):
    with (folder/"frames.csv").open(encoding="utf-8-sig") as f:
        frames = [(r["file"],float(r["seconds"])) for r in csv.DictReader(f)]
    assert len(frames) >= 8, f"Insufficient frames in {folder}"
    audio = listen(folder/"master.wav")
    assert audio["peakDbfs"] > -70, ("master mix was silent", audio)
    assert audio["peakDbfs"] <= .1, ("master clipped", audio)
    # PTS come from actual presentation times. Hold the first rendered frame until its original timestamp.
    times = [0] + [t for _,t in frames[1:]] + [max(audio["duration"],frames[-1][1]+.025)]
    lines=[]
    for i,(name,t) in enumerate(frames):
        assert (folder/name).exists() and abs(t-audio["duration"])<65
        assert times[i+1] > times[i]
        lines.extend([f"file '{name}'",f"duration {times[i+1]-times[i]:.6f}"])
    lines.append(f"file '{frames[-1][0]}'")
    (folder/"take.ffconcat").write_text("ffconcat version 1.0\n"+"\n".join(lines)+"\n",encoding="ascii")
    movie=out/"take.mp4"
    ff=imageio_ffmpeg.get_ffmpeg_exe()
    subprocess.run([ff,"-v","warning","-y","-f","concat","-safe","0","-i","take.ffconcat","-i","master-encoder.wav",
        "-vf","scale=1280:720:force_original_aspect_ratio=decrease,pad=1280:720:(ow-iw)/2:(oh-ih)/2,setsar=1",
        "-r","30","-c:v","libx264","-preset","fast","-crf","18","-pix_fmt","yuv420p",
        "-c:a","aac","-b:a","192k","-ac","2","-movflags","+faststart","-shortest",str(movie)],
        cwd=folder,check=True)
    times_between = np.diff([t for _,t in frames])
    im=Image.open(folder/frames[len(frames)//2][0])
    im.save(out/"view.jpg",quality=92)
    return {"master":audio,"frames":len(frames),"sourceSize":list(im.size),
            "medianCaptureInterval":round(float(np.median(times_between)),4),
            "captureP95Interval":round(float(np.percentile(times_between,95)),4),
            "duration":round(times[-1],3),"folder":str(folder),"videoBytes":movie.stat().st_size}


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe",type=Path,required=True)
    parser.add_argument("--editor",action="store_true")
    parser.add_argument("--take",choices=TAKES,required=True)
    parser.add_argument("--seconds",type=float)
    parser.add_argument("--quality",type=int,choices=range(5),default=1,help="Private driver graphics preset, Low through Cinematic")
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--existing",type=Path,help="Re-encode an existing private Take folder")
    args=parser.parse_args()
    exe=args.exe.resolve(strict=True)
    out=args.output.resolve();out.mkdir(exist_ok=True,parents=True)
    if args.existing:
        folder=args.existing.resolve(strict=True)
    else:
        profile=PROJECT/"Saved/QAProfiles"/("Film-"+args.take+"-"+uuid.uuid4().hex[:8]);profile.mkdir(parents=True)
        prefs=profile/"Saved/Config"/("WindowsEditor" if args.editor else "Windows")
        prefs.mkdir(parents=True)
        ini=(PROJECT/"Config/DefaultGameUserSettings.ini").read_text(encoding="utf-8-sig")
        ini=re.sub(r"(?m)^(sg\.(?!ResolutionQuality)\w+Quality)=\d+",lambda m:f"{m[1]}={args.quality}",ini)
        ini=re.sub(r"(?m)^sg\.ResolutionQuality=\d+",f"sg.ResolutionQuality={85 if args.quality==0 else 100}",ini)
        ini+="\n[/Script/Engine.GameUserSettings]\nVersion=5\n\n[DustCircuit.Display]\nUpdatedRenderScale=True\n"
        (prefs/"GameUserSettings.ini").write_text(ini,encoding="utf-8")
        (prefs/"Engine.ini").write_text("[Audio]\nUnfocusedVolumeMultiplier=1.0\n",encoding="utf-8")
        type_="race" if args.take in RACE_ARENAS else args.take
        cmd=[str(exe)]+([str(PROJECT/"DustCircuit.uproject"),"-game"] if args.editor else [])
        cmd += [f"-CircuitRecord={type_}",f"-CircuitRecordSeconds={args.seconds or TAKES[args.take]}",
                f"-UserDir={profile.as_posix()}/","-RenderOffScreen","-windowed","-ForceRes","-ResX=1280","-ResY=720",
                "-d3d12","-AudioMixer","-ini:Engine:[Audio]:UnfocusedVolumeMultiplier=1.0",f"-abslog={profile/'run.log'}",
                "-NoVSync","-Unattended","-NoSplash","-NoSourceControl"]
        if args.take in RACE_ARENAS:
            seed={"granite":9421,"armory":2812}.get(args.take,70391)
            if args.take=="armory": cmd.append("-CircuitArmoryCheck")
            cmd += [f"-CircuitPlaytest={profile.name}",f"-CircuitArena={RACE_ARENAS[args.take]}",f"-CircuitSeed={seed}",f"-CircuitQuality={args.quality}","-CircuitTestRate=1"]
        if args.take=="transit": cmd += ["-CircuitTransitCheck","-CircuitTransitFilm"]
        print(profile,flush=True)
        with (profile/"capture.log").open("w") as log:
            subprocess.run(cmd,cwd=exe.parent,stdout=log,stderr=subprocess.STDOUT,timeout=155,check=True)
        folder=profile/"Saved/Playtests/Take"
    data=convert(folder,out)
    if args.editor: binary=exe
    else: binary=exe.parent/"DustCircuit/Binaries/Win64/DustCircuit-Win64-Shipping.exe"
    with binary.open("rb") as f:data["binarySha256"]=hashlib.file_digest(f,"sha256").hexdigest()
    data["take"]=args.take;data["editor"]=args.editor;data["quality"]=args.quality
    (out/"take.json").write_text(json.dumps(data,indent=2)+"\n",encoding="utf-8")
    print(json.dumps(data,indent=2),flush=True)


if __name__=="__main__":
    main()
