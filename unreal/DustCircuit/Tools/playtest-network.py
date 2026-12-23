"""Run a listen host and an independent guest through a complete Dust Circuit match."""
import argparse
import configparser
import json
from pathlib import Path
import subprocess
import time
from uuid import uuid4

PROJECT = Path(__file__).resolve().parents[1]
DISTRICTS = ("CinderBasin", "WhiteoutRelay", "TidebreakPort", "EmberCaldera", "Terrain001", "Terrain002", "OsmicRally", "SmallCircuit")
FORMATS = ("solo", "duos", "5v5")


def run(executable, editor, arena, mode, seed, visible, guests, width, height, port=0, verify_combat=False, discover=False, verify_damage=False, verify_squad=False, verify_weapons=False, bot_difficulty=None, verify_liveries=False, verify_boost=False, verify_menu=False):
    run_id = "Online-" + uuid4().hex[:8]
    root = PROJECT / "Saved/QAProfiles" / run_id
    root.mkdir(parents=True)
    print(root, flush=True)
    common = [str(executable)]
    if editor:
        common.extend([str(PROJECT / "DustCircuit.uproject"), "-game"])
    common += ["-windowed", "-ForceRes", f"-ResX={width}", f"-ResY={height}", "-d3d11",
               "-NoSplash", "-NoVSync", "-unattended", "-NoSourceControl", "-NoAutoSave"]
    if not visible:
        common.append("-RenderOffScreen")
    procs = []
    streams = []

    def launch(role, args):
        profile = root / role
        profile.mkdir()
        if verify_liveries:
            platform = "WindowsEditor" if editor else "Windows"
            config = profile / "Saved/Config" / platform / "GameUserSettings.ini"
            config.parent.mkdir(parents=True)
            config.write_text("[DustCircuit.Player]\nBuggyLivery=%d\n" % (1 if role == "host" else 4), encoding="utf-8")
        log = (root / (role + "-console.txt")).open("w")
        streams.append(log)
        proc = subprocess.Popen(common + args + [f"-UserDir={profile.as_posix()}/", f"-abslog={(root/(role+'.log')).as_posix()}"],
                                cwd=executable.parent, stdout=log, stderr=subprocess.STDOUT)
        procs.append(proc)
        return proc

    try:
        host = launch("host", ["-CircuitHost", f"-port={port}", f"-CircuitPlaytest={run_id}",
                                f"-CircuitArena={arena}", f"-CircuitTestFormat={FORMATS.index(mode)}",
                                f"-CircuitSeed={seed}", f"-CircuitTestHumans={guests + 1}", "-CircuitTestRate=3"]
                      + ([f"-CircuitBotDifficulty={bot_difficulty}"] if bot_difficulty else []))
        deadline = time.monotonic() + 100
        grid = root / "host/Saved/Playtests/Network/listening.txt"
        while True:
            try:
                published = grid.read_text(encoding="utf-8-sig").strip()
            except (FileNotFoundError, PermissionError):
                published = ""
            if published.isdecimal() and 0 < int(published) <= 65535:
                port = int(published)
                print(f"Host listening on UDP {port}", flush=True)
                break
            if host.poll() is not None or time.monotonic() > deadline:
                raise RuntimeError(f"Host did not open the grid. See {root}")
            time.sleep(.25)
        clients = {}
        for index in range(guests):
            role = "guest" if index == 0 else f"guest-{index+1}"
            address = "-CircuitFindLan" if discover else f"-CircuitJoin=127.0.0.1:{port}"
            options = [address, "-CircuitGuestCheck"]
            if verify_boost and index==0:
                options.append("-CircuitBoostCheck")
            if verify_menu and index==0:
                options.append("-CircuitLiveMenuCheck")
            if verify_liveries:
                options.append("-CircuitNetworkLiveries")
            if verify_squad and index == 0:
                options.append("-CircuitSquadCheck")
            if index and guests > 3:
                options += ["-nullrhi", "-nosound"]
            clients[role] = launch(role, options)
        deadline = time.monotonic() + 320
        for proc in clients.values():
            proc.wait(timeout=max(1, deadline - time.monotonic()))
        host.wait(timeout=45)
        if any(proc.returncode for proc in procs):
            raise RuntimeError(f"At least one game process exited abnormally. See {root}")
        server = json.loads((root / "host/Saved/Playtests" / run_id / "match.json").read_text(encoding="utf-8-sig"))
        clients = [json.loads((root / role / "Saved/Playtests/Network/guest.json").read_text(encoding="utf-8-sig")) for role in clients]
        assert len({record["seat"] for record in clients}) == guests
        assert all(record["humans"] == guests + 1 and record["winner"] == clients[0]["winner"] for record in clients)
        if discover:
            assert all(c.get("discoveredGamePort")==port for c in clients), clients
        client = clients[0]
        if verify_squad:
            caller_team = server["standings"][client["seat"]]["team"]
            assert server["squadCalls"] == 1, server["squadCalls"]
            for guest in clients:
                same_team = server["standings"][guest["seat"]]["team"] == caller_team
                assert guest["sawSquadRally"] == same_team, (guest["seat"], same_team, guest["sawSquadRally"])
        if verify_menu:
            menu = json.loads((root / "guest/Saved/Playtests/Network/live-menu.json").read_text(encoding="utf-8-sig"))
            assert len(menu) == 6 and all(menu.values()), menu
            print("live menu", menu)
        seat = client["seat"]
        standings = server["standings"]
        if verify_boost:
            assert standings[seat]["boostSeconds"]>0 and standings[seat]["boostSpent"]>0, standings[seat]
            assert client["sawGuestBoost"] and client["leastGuestBoost"]<100, client
        if verify_liveries:
            assert standings[0]["livery"] == 1 and all(r["liveryVisible"] for r in standings), standings
            for guest in clients:
                assert standings[guest["seat"]]["livery"] == 4, standings[guest["seat"]]
                assert guest["hostLivery"] == 1 and guest["hostLiveryVisible"], guest
                assert guest["ownLivery"] == 4 and guest["ownLiveryVisible"], guest
        assert 0 < seat < 10 and client["entrants"] == server["entrants"] == 10
        assert client["humans"] == guests + 1 and client["teams"] == server["teamsAlive"] == 1
        assert standings[client["winner"]]["name"] == server["winner"]
        assert abs(server["matchSeconds"] - client["clock"]) < .6
        assert client["viewResolved"] and client["distanceM"] > 10
        alive_mask = sum(1 << index for index, driver in enumerate(standings) if driver["alive"])
        assert client.get("replayFrames", 0) > 2, "Guest did not record a map replay"
        assert client["introShots"] == client["finaleShots"] == 1, "Guest did not see the opening and winner shots once"
        assert client["guestCameraSwitches"] == 2, "Guest camera did not switch to hood and back"
        for guest in clients:
            if "replayAliveMask" in guest:  # Extra clients can run without a renderer.
                assert guest["replayAliveMask"] == alive_mask, (guest["seat"], guest["replayAliveMask"], alive_mask)
        for record in clients:
            driver = standings[record["seat"]]
            assert record["shots"] == driver["shots"] and record["boxes"] == driver["boxesBroken"]
            assert record["blockingWrecks"] == 0, "A guest can still collide with a wreck"
            assert 0 <= record["resolvedWrecks"] <= sum(not car["alive"] for car in standings)
        if arena in ("Terrain001", "Terrain002"):
            assert all(0 <= c["supplySite"] < server["landmarks"] for c in clients)
            for field, guest_flag in (("duelWarningAt","surgeWarning"),("duelSurgeAt","surgeActive")):
                started = server[field]
                if 0 <= started < server["matchSeconds"]-1:
                    assert all(c[guest_flag] for c in clients), guest_flag
        if verify_weapons:
            for record in (server,client):
                assert 0 < record["visibleWeaponKicks"] == record["nearbyDischarges"] and record["unresolvedWeaponKicks"] == 0, record["unresolvedWeaponKicks"]
                assert record["visibleWeaponKinds"] & 1 and record["visibleWeaponKinds"] & 14, record["visibleWeaponKinds"]
        if verify_damage:
            for record in (server, client):
                assert record["damageHudEvents"] > 0 and record["damageHudKinds"] & 6, "Driver never saw incoming weapons fire"
        assert client["shots"] > 0
        if verify_combat:
            driver=standings[seat]
            assert driver["standardShots"] > 0 and sum(item["used"] for item in driver["inventory"][:3]) > 0
            assert client["nearbyDischarges"] > 0 and client["spottedSamples"] > 0
        assert server["format"] == FORMATS.index(mode) and server["map"].endswith(arena)
        if bot_difficulty:
            assert server["selectedBotDifficulty"] == bot_difficulty
            assert server["activeBotDifficulty"] == (bot_difficulty if mode == "solo" else "Medium")
        for car in standings:
            for item in car["inventory"]:
                assert item["granted"] == sum(item[k] for k in ("used", "held", "dropped", "discarded"))
        for index, record in enumerate(clients):
            role = "guest" if index == 0 else f"guest-{index+1}"
            settings = configparser.RawConfigParser(strict=False)
            platform = "WindowsEditor" if editor else "Windows"
            settings.read(root / role / "Saved/Config" / platform / "GameUserSettings.ini", encoding="utf-8-sig")
            section = "DustCircuit.Driver." + ["Solo", "Duos", "FiveVsFive"][FORMATS.index(mode)]
            driver = standings[record["seat"]]
            assert settings.getint(section, "Finishes") == 1
            assert settings.getint(section, "Wins") == int(driver["team"] == server["winningTeam"])
            assert settings.getint(section, "BestEliminations") == driver["kills"]
            # Guests settle their own XP from replicated results. Contracts can only add to it.
            teams = len({car["teamPlace"] for car in standings})
            base = (100 + round(180*(teams-driver["teamPlace"])/(teams-1)) + 200*(driver["teamPlace"] == 1)
                    + 50*driver["kills"] + min(250, int(driver["damageDealt"]*.25)) + 5*min(20, driver["boxesBroken"]))
            xp = settings.getint("DustCircuit.Career", "Xp")
            assert base-3 <= xp <= base+700, (role, xp, base)
            assert settings.getint("DustCircuit.Career", "NextContract") >= 3
            print(role, "XP", xp, "expected at least", base)
            assert settings.get("DustCircuit.Multiplayer", "RecentHost").endswith(f":{port}")
        print(json.dumps(clients, indent=2))
    finally:
        for proc in reversed(procs):
            if proc.poll() is None:
                # A packaged launcher waits on its Shipping child. End only this test's process tree.
                subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)
        for stream in streams:
            stream.close()


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--exe", type=Path, required=True)
    cli.add_argument("--editor", action="store_true")
    cli.add_argument("--arena", choices=DISTRICTS, default="CinderBasin")
    cli.add_argument("--mode", choices=FORMATS, default="duos")
    cli.add_argument("--seed", type=int, default=91430)
    cli.add_argument("--visible", action="store_true")
    cli.add_argument("--width", type=int, default=960)
    cli.add_argument("--height", type=int, default=540)
    cli.add_argument("--bot-difficulty", choices=["Easy", "Medium", "Hard"], help="Select and verify the host's bot difficulty")
    cli.add_argument("--guests", type=int, choices=range(1, 10), default=1)
    cli.add_argument("--port", type=int, default=0, help="Requested host UDP port (default: OS-assigned)")
    cli.add_argument("--verify-combat",action="store_true",help="Verify the rendered guest sees discharges and spots rivals and the host records both triggers")
    cli.add_argument("--discover",action="store_true",help="Join through the real nearby lobby list without supplying an address")
    cli.add_argument("--verify-damage", action="store_true", help="Require incoming weapons fire on both rendered driver HUDs")
    cli.add_argument("--verify-squad",action="store_true",help="Send a team rally from the guest and verify authoritative replication")
    cli.add_argument("--verify-weapons",action="store_true",help="Require standard and looted weapon events on resolved local and guest render components")
    cli.add_argument("--verify-liveries", action="store_true", help="Check two independent paint preferences on the actual host and guest chassis")
    cli.add_argument("--verify-menu", action="store_true", help="Open options and the leave prompt on the guest while the race runs")
    cli.add_argument("--verify-boost", action="store_true", help="Request boost from the guest and check host spending and replicated charge")
    opts = cli.parse_args()
    if not 0 <= opts.port <= 65535:
        cli.error("--port must be between 0 and 65535")
    run(opts.exe.resolve(), opts.editor, opts.arena, opts.mode, opts.seed, opts.visible, opts.guests, opts.width, opts.height, opts.port, opts.verify_combat, opts.discover, opts.verify_damage, opts.verify_squad, opts.verify_weapons, opts.bot_difficulty, opts.verify_liveries, opts.verify_boost, opts.verify_menu)

