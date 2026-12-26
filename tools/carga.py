"""Prueba de carga: cuantos jugadores aguanta el worldserver
(docs/arquitectura/prueba-de-carga.md). La lanza tools/carga.ps1:

    powershell -ExecutionPolicy Bypass -File tools/carga.ps1

Arranca un authserver y un worldserver propios (puertos 7600 y 7601, bases de
datos nuevas), prepara las cuentas de los bots y sube por escalones. En cada
uno mide el tick, la memoria, el ancho de banda, la latencia y las
desconexiones. Para solo si el servidor no llega o si al ordenador le queda
poca memoria. Deja informe.md y resultado.json en la carpeta de salida.
"""

from __future__ import annotations

import argparse
import ctypes
import json
import math
import os
import queue
import secrets
import shutil
import socket
import sqlite3
import subprocess
import sys
import threading
import time
from contextlib import closing
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
AUTH_PORT, WORLD_PORT = 7600, 7601  # 7400-7401 are the normal ones, 7500-7501 those of jugar.ps1
TICK_MS = 50
MOVE_MS = 250  # from the input to its confirmation: above this, one notices it when walking
FOREIGN_CPU_PCT = 25  # of the whole computer, used by other programs: above this, do not trust the measurement
UDP_IP_HEADER = 28  # bytes per datagram that ENet does not count
LEVEL = 12  # from 10 on there is PvP (05) and one may choose in the Breaches (18)
# An open meadow of a contested zone, with room for everybody (the one of tools/multijugador.py).
CROWD = (2167.5, 2108.5)
CROWD_RADIUS = 7
START, GRAVEYARD = 0, 2  # kinds of place that tf_worldmap prints (PoiKind)
PHASES = ("poll", "sessions", "systems", "db", "flush")


# --- Pure rules (tools/tests/test_carga.py) --------------------------------------

def percentile(values: list[float], p: float) -> float:
    """Nearest rank. 0 without values."""
    if not values:
        return 0.0
    ordered = sorted(values)
    return ordered[max(0, math.ceil(p / 100 * len(ordered)) - 1)]


def tick_summary(rows: list[dict]) -> dict:
    """Of the ticks of one step (rows of the trace of the server, in microseconds)."""
    work = [row["work_us"] / 1000 for row in rows]
    gaps = [(b["at_us"] - a["at_us"]) / 1000 for a, b in zip(rows, rows[1:])]
    total = sum(work) or 1
    return {
        "ticks": len(rows),
        "p50": percentile(work, 50), "p95": percentile(work, 95), "p99": percentile(work, 99), "max": max(work, default=0),
        "over_budget_pct": 100 * sum(w > TICK_MS for w in work) / len(work) if work else 0,
        "ticks_per_second": 1000 / (sum(gaps) / len(gaps)) if gaps else 0,
        "share_pct": {phase: 100 * sum(row[f"{phase}_us"] for row in rows) / 1000 / total for phase in PHASES},
    }


def problems_of(step: dict) -> list[str]:
    """Why this many players is too many. Empty: the server holds them."""
    found = []
    if step["tick"]["p95"] > TICK_MS:
        found.append(f"tick p95 de {step['tick']['p95']:.0f} ms (el presupuesto es {TICK_MS})")
    if step["move_ms"]["p95"] > MOVE_MS:
        found.append(f"el movimiento tarda {step['move_ms']['p95']:.0f} ms en confirmarse (el máximo es {MOVE_MS})")
    if step["lost"] > 0:
        found.append(f"{step['lost']} desconexiones")
    if step["playing"] < step["bots"] - step["lost"]:
        found.append(f"solo entraron {step['playing']} de {step['bots']}")
    return found


def is_reliable(step: dict) -> bool:
    """False if the bots themselves were late (then the latency is theirs, not
    the server's) or if other programs were using the computer."""
    return step["bot_round_p95_ms"] <= 25 and step["foreign_cpu_pct"] <= FOREIGN_CPU_PCT


def limit_of(steps: list[dict]) -> tuple[int, int | None]:
    """(most players that it held, fewest that were too many or None)."""
    held = 0
    for step in steps:
        if step["problems"]:
            return held, step["bots"]
        held = step["bots"]
    return held, None


def scatter(places: list[tuple[float, float]], count: int) -> list[tuple[float, float]]:
    """Where each bot goes: one place each, and round again when they run out."""
    if not places:
        raise ValueError("no hay sitios")
    return [places[i % len(places)] for i in range(count)]


def crowd_spot(index: int) -> tuple[float, float]:
    """A sunflower around CROWD: together, but not one on top of the other."""
    distance = CROWD_RADIUS * math.sqrt((index % 200 + 0.5) / 200)
    angle = index * 2.39996
    return CROWD[0] + distance * math.cos(angle), CROWD[1] + distance * math.sin(angle)


def bell_offset(now_utc_minutes: int, minutes_until_bell: int) -> int:
    """Breaches.UtcOffsetMinutes so that the next bell (00:00, 06:00... local
    time) rings in that many minutes. The rest of the clock does not change."""
    return (360 - minutes_until_bell - now_utc_minutes) % 360


# --- The computer -----------------------------------------------------------------

class _MemoryStatus(ctypes.Structure):
    _fields_ = [("length", ctypes.c_ulong), ("load", ctypes.c_ulong)] + [
        (n, ctypes.c_ulonglong) for n in ("total", "free", "total_page", "free_page", "total_virtual", "free_virtual", "extended")]


class _ProcessMemory(ctypes.Structure):
    _fields_ = [("cb", ctypes.c_ulong), ("faults", ctypes.c_ulong)] + [
        (n, ctypes.c_size_t) for n in ("peak", "now", "a", "b", "c", "d", "private", "peak_private")]


def free_memory_mb() -> float:
    """The smaller of free RAM and free commit: whichever runs out first."""
    status = _MemoryStatus(length=ctypes.sizeof(_MemoryStatus))
    ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status))
    return min(status.free, status.free_page) / 2**20


def private_memory_mb(process: subprocess.Popen) -> float:
    counters = _ProcessMemory(cb=ctypes.sizeof(_ProcessMemory))
    ctypes.windll.psapi.GetProcessMemoryInfo(ctypes.c_void_p(int(process._handle)), ctypes.byref(counters), counters.cb)
    return counters.private / 2**20


def _seconds(filetime: ctypes.c_ulonglong) -> float:
    return filetime.value / 1e7


def cpu_seconds(process: subprocess.Popen) -> float:
    times = [ctypes.c_ulonglong() for _ in range(4)]
    ctypes.windll.kernel32.GetProcessTimes(ctypes.c_void_p(int(process._handle)), *(ctypes.byref(t) for t in times))
    return _seconds(times[2]) + _seconds(times[3])


def normal_priority() -> None:
    """tools/turno.ps1 lowers it, and the servers would inherit it."""
    kernel = ctypes.windll.kernel32
    kernel.GetCurrentProcess.restype = ctypes.c_void_p
    kernel.SetPriorityClass(ctypes.c_void_p(kernel.GetCurrentProcess()), 0x20)


def computer_cpu() -> tuple[float, float]:
    """(idle, total) seconds of all the cores since it started."""
    idle, kernel, user = (ctypes.c_ulonglong() for _ in range(3))
    ctypes.windll.kernel32.GetSystemTimes(ctypes.byref(idle), ctypes.byref(kernel), ctypes.byref(user))
    return _seconds(idle), _seconds(kernel) + _seconds(user)  # the kernel time includes the idle one


class CpuWatch:
    """How much processor this test and the other programs use from now on."""

    def __init__(self, world: subprocess.Popen, bots: subprocess.Popen):
        self.processes = (world, bots)
        self.since, self.used, self.computer = time.monotonic(), [cpu_seconds(p) for p in self.processes], computer_cpu()

    def read(self) -> tuple[float, float, float]:
        """(cores of the worldserver, cores of the bots, % of the computer that others use)."""
        seconds = max(1e-6, time.monotonic() - self.since)
        world, bots = (cpu_seconds(p) - before for p, before in zip(self.processes, self.used))
        idle, total = (now - before for now, before in zip(computer_cpu(), self.computer))
        return world / seconds, bots / seconds, max(0.0, 100 * (total - idle - world - bots) / max(1e-6, total))


# --- Servers ------------------------------------------------------------------------

class Realm:
    """An authserver and a worldserver of this test only."""

    def __init__(self, binaries: Path, folder: Path, options: argparse.Namespace):
        self.folder, self.options = folder, options
        self.processes: dict[str, subprocess.Popen] = {}
        self.logs: list = []
        folder.mkdir(parents=True, exist_ok=True)
        for name in ("authserver", "worldserver", "tf_devcert", "tf_worldmap", "tf_loadbots"):
            shutil.copy2(binaries / f"{name}.exe", folder)  # so that one may compile meanwhile
        self.auth_db, self.characters_db = folder / "auth.db", folder / "characters.db"
        self.clean_db = folder / "characters.limpia.db"  # before anybody plays

    def write_config(self) -> None:
        self._run("tf_devcert", "cert.pem", "key.pem", "2")
        now = time.gmtime()
        minutes = self.options.campana or 180  # without --campana, no bell rings in the middle
        self._config("authserver", {
            "Auth.Port": AUTH_PORT, "Database.Auth": self.auth_db.as_posix(), "Auth.AllowPlainHttp": 0,
            "Auth.TlsCertFile": (self.folder / "cert.pem").as_posix(), "Auth.TlsKeyFile": (self.folder / "key.pem").as_posix(),
            "Auth.HashKey": secrets.token_hex(32),
            # All the bots come from the same IP: these limits are for people.
            "Auth.RegistrationsPerIpPerDay": 100000, "Auth.TicketsPerMinute": 100})
        self._config("worldserver", {
            "World.Port": WORLD_PORT, "Database.Auth": self.auth_db.as_posix(), "Database.Characters": self.characters_db.as_posix(),
            "World.EncryptPackets": 0 if self.options.sin_cifrar else 1, "World.SummaryIntervalSeconds": 1,
            "World.TickTraceFile": (self.folder / "ticks.csv").as_posix(), "World.MaxConnections": 2000,
            "Characters.StartLevel": LEVEL, "Console.Enabled": 0,
            "Persistence.BackupDir": (self.folder / "backups").as_posix(), "Persistence.BackupIntervalMinutes": 0,
            "Breaches.EuSummerTime": 0, "Breaches.LockMinutes": 0, "Breaches.MinOnlineMinutes": 0,
            "Breaches.UtcOffsetMinutes": bell_offset(now.tm_hour * 60 + now.tm_min, minutes)})

    def _config(self, service: str, values: dict) -> None:
        source = ROOT / "server" / "config"
        lines = (source / f"{service}.conf.dist").read_text(encoding="utf-8").splitlines()
        lines = [line for line in lines if line.split("=")[0].strip() not in values]
        lines += [f"{key} = {value}" for key, value in values.items()]
        (self.folder / f"{service}.conf").write_text("\n".join(lines) + "\n", encoding="utf-8")
        shutil.copytree(source / f"{service}.d", self.folder / f"{service}.d", dirs_exist_ok=True)

    def _run(self, program: str, *arguments: str) -> str:
        done = subprocess.run([self.folder / f"{program}.exe", *arguments], cwd=self.folder, capture_output=True, text=True, encoding="utf-8")
        if done.returncode:
            raise RuntimeError(f"{program} ha fallado: {done.stderr.strip()}")
        return done.stdout

    def places(self) -> list[dict]:
        return json.loads(self._run("tf_worldmap"))["pois"]

    def start(self, service: str, ready: str, seconds: float = 90) -> None:
        log_path = self.folder / f"{service}.log"
        log = open(log_path, "wb")
        self.logs.append(log)
        process = subprocess.Popen([self.folder / f"{service}.exe", "--config", self.folder / f"{service}.conf"], cwd=self.folder,
                                   stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, creationflags=subprocess.CREATE_NO_WINDOW)
        self.processes[service] = process
        deadline = time.monotonic() + seconds
        while f'"event":"{ready}"' not in log_path.read_text(encoding="utf-8", errors="replace"):
            if process.poll() is not None or time.monotonic() > deadline:
                raise RuntimeError(f"{service} no ha arrancado: mira {log_path}")
            time.sleep(0.25)

    def kill(self, service: str) -> None:
        process = self.processes.pop(service)
        if process.poll() is None:
            process.kill()  # nothing is lost: SQLite commits as it goes and these databases are thrown away
        process.wait()

    def stop(self) -> None:
        for service in list(self.processes):
            self.kill(service)
        for log in self.logs:
            log.close()
        self.logs.clear()

    def ticks(self, since_us: int, until_us: int) -> list[dict]:
        rows = []
        lines = (self.folder / "ticks.csv").read_text(encoding="utf-8").splitlines()
        names = lines[0].split(",")
        for line in lines[1:]:
            values = line.split(",")
            if len(values) == len(names) and since_us <= int(values[0]) < until_us:  # the last line may be half written
                rows.append(dict(zip(names, map(int, values))))
        return rows

    def counters(self, since: float, until: float) -> dict[str, int]:
        """Counters of the server (metrics.counter) between two moments."""
        totals: dict[str, int] = {}
        stamp = lambda t: time.strftime("%Y-%m-%dT%H:%M:%S", time.gmtime(t))
        first, last = stamp(since), stamp(until)
        with open(self.folder / "worldserver.log", encoding="utf-8", errors="replace") as log:
            for line in log:
                if '"event":"metrics.counter"' not in line or not first < line[7:26] <= last:
                    continue
                entry = json.loads(line)
                totals[entry["name"]] = totals.get(entry["name"], 0) + entry["value"]
        return totals


def copy_database(source: Path, target: Path) -> None:
    for leftover in (target, Path(f"{target}-wal"), Path(f"{target}-shm")):
        leftover.unlink(missing_ok=True)
    with closing(sqlite3.connect(source)) as a, closing(sqlite3.connect(target)) as b:
        a.backup(b)


def place_characters(realm: Realm, bots: int, crowd: bool, places: list[dict]) -> None:
    """With the server stopped: everybody new, at LEVEL and in its place."""
    copy_database(realm.clean_db, realm.characters_db)
    regions = [b["region_id"] for b in json.loads((ROOT / "server/data/s18_breaches/brechas.json").read_text(encoding="utf-8"))["brechas"]]
    with closing(sqlite3.connect(realm.characters_db)) as db, db:
        rows = db.execute("SELECT guid, race_id FROM characters ORDER BY guid").fetchall()
        if len(rows) < bots:
            raise RuntimeError(f"solo hay {len(rows)} personajes de {bots}")
        for faction in (1, 2):
            guids = [guid for guid, race in rows if (1 if race <= 4 else 2) == faction]
            free = [(p["x"], p["y"]) for p in places if p["kind"] == GRAVEYARD and p["faction"] in (0, faction)]
            spots = [crowd_spot(guid) for guid in guids] if crowd else scatter(free, len(guids))
            db.executemany("UPDATE characters SET map_id = 0, position_x = ?, position_y = ?, level = ? WHERE guid = ?",
                           [(x, y, LEVEL, guid) for guid, (x, y) in zip(guids, spots)])
        db.executemany("INSERT OR IGNORE INTO character_exploration (guid, region_id, discovered_at) VALUES (?, ?, ?)",
                       [(guid, region, int(time.time())) for guid, _ in rows for region in regions])


# --- Bots ----------------------------------------------------------------------------

class Bots:
    """tf_loadbots, driven by its standard input."""

    def __init__(self, realm: Realm, count: int, crowd: bool, options: argparse.Namespace, password: str):
        arguments = [realm.folder / "tf_loadbots.exe", "run", "--bots", str(count), "--auth", f"https://127.0.0.1:{AUTH_PORT}",
                     "--threads", str(options.hilos), "--ramp", str(options.entradas_por_segundo)]
        arguments += ["--crowd"] if crowd else []
        arguments += ["--plain"] if options.sin_cifrar else []
        self.errors = open(realm.folder / "bots.log", "wb")
        self.process = subprocess.Popen(arguments, cwd=realm.folder, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=self.errors,
                                        env={**os.environ, "TF_LOAD_PASSWORD": password}, text=True, encoding="utf-8",
                                        creationflags=subprocess.CREATE_NO_WINDOW)
        self.lines: queue.Queue = queue.Queue()
        threading.Thread(target=self._read, daemon=True).start()
        self._answer()

    def _read(self) -> None:
        for line in self.process.stdout:
            self.lines.put(json.loads(line))

    def _answer(self) -> dict:
        try:
            return self.lines.get(timeout=30)
        except queue.Empty:
            raise RuntimeError("los bots no contestan: mira bots.log") from None

    def ask(self, order: str) -> dict:
        self.process.stdin.write(order + "\n")
        self.process.stdin.flush()
        return self._answer()

    def stop(self) -> None:
        try:
            self.process.communicate("quit\n", timeout=10)
        except (subprocess.TimeoutExpired, OSError, ValueError):
            self.process.kill()
            self.process.wait()
        self.errors.close()


class LowMemory(Exception):
    pass


def check_memory(margin_mb: float) -> float:
    free = free_memory_mb()
    if free < margin_mb:
        raise LowMemory(f"quedan {free:.0f} MB libres y el margen es {margin_mb:.0f}")
    return free


def wait_for_quiet(world: subprocess.Popen, bots: subprocess.Popen, options: argparse.Namespace) -> None:
    """Until the other programs leave the computer alone for a moment, or --espera seconds."""
    deadline = time.monotonic() + options.espera
    while time.monotonic() < deadline and world.poll() is None:
        watch = CpuWatch(world, bots)
        time.sleep(1.5)
        check_memory(options.margen_mb)
        if watch.read()[2] <= FOREIGN_CPU_PCT * 0.8:
            return


def run_step(realm: Realm, bots: Bots, count: int, options: argparse.Namespace) -> dict:
    """More bots until there are `count`, a moment to settle, and the measurement."""
    world = realm.processes["worldserver"]
    entering_since = time.time()
    status = bots.ask(f"bots {count}")
    deadline = time.monotonic() + 30 + count / options.entradas_por_segundo * 2
    while time.monotonic() < deadline:
        phases = status["phases"]
        if phases.get("playing", 0) + phases.get("failed", 0) + status["logins_failed"] >= count or world.poll() is not None:
            break
        check_memory(options.margen_mb)
        time.sleep(0.5)
        status = bots.ask("status")
    entering = bots.ask("report")
    lost_entering = entering["phases"].get("failed", 0) + entering["logins_failed"]
    time.sleep(options.asentar)
    wait_for_quiet(world, bots.process, options)

    bots.ask("measure")
    since, watch = time.time(), CpuWatch(world, bots.process)
    free, memory = [], []
    while time.time() - since < options.segundos and world.poll() is None:
        free.append(check_memory(options.margen_mb))
        memory.append(private_memory_mb(world))
        time.sleep(0.5)
    until = time.time()
    world_cores, bots_cores, foreign = watch.read()
    report = bots.ask("report")
    if world.poll() is not None:
        raise RuntimeError("el worldserver se ha caido: mira worldserver.log")

    counters = realm.counters(since, until)
    overhead = lambda way: report[f"{way}_bytes_per_player_s"] + UDP_IP_HEADER * report[f"{way}_datagrams_per_player_s"]
    step = {
        "bots": count, "playing": report["phases"].get("playing", 0),
        "lost": report["phases"].get("failed", 0) + report["logins_failed"], "lost_entering": lost_entering,
        "tickets_refused": report["tickets_refused"],  # since the first step
        "reasons": {k: v for k, v in {**entering["counters"], **report["counters"]}.items() if k.startswith("lost.")},
        "seconds": until - since,
        "tick": tick_summary(realm.ticks(int(since * 1e6), int(until * 1e6))),
        "worst_tick_entering_ms": max((r["work_us"] / 1000 for r in realm.ticks(int(entering_since * 1e6), int(since * 1e6))), default=0),
        "server_memory_mb": max(memory, default=0), "free_memory_mb": min(free, default=0),
        "server_cpu_cores": world_cores,
        "bots_cpu_cores": bots_cores, "foreign_cpu_pct": foreign,
        "down_kbit_s": overhead("down") * 8 / 1000, "up_kbit_s": overhead("up") * 8 / 1000,
        "ping_ms": report["ping_ms"], "move_ms": report["move_ms"], "login_ms": entering["login_ms"], "enter_ms": entering["enter_ms"],
        "bot_round_p95_ms": report["bot_round_ms"]["p95"], "dead": report["dead"],
        "known_entities": report["known_entities_per_player"], "bot_counters": report["counters"], "server_counters": counters,
    }
    step["problems"] = problems_of(step)
    step["reliable"] = is_reliable(step)
    return step


# --- The report --------------------------------------------------------------------------

def top(counters: dict[str, int], prefix: str, suffix: str = "", count: int = 6) -> list[tuple[str, int]]:
    found = [(k[len(prefix):len(k) - len(suffix) or None], v) for k, v in counters.items() if k.startswith(prefix) and k.endswith(suffix)]
    return sorted(found, key=lambda item: -item[1])[:count]


def step_line(step: dict) -> str:
    tick = step["tick"]
    return (f"| {step['bots']} | {tick['p50']:.1f} | {tick['p95']:.1f} | {tick['p99']:.1f} | {tick['max']:.0f} | {tick['ticks_per_second']:.1f} "
            f"| {step['move_ms']['p50']:.0f} / {step['move_ms']['p95']:.0f} | {step['ping_ms']['p50']:.0f} / {step['ping_ms']['p95']:.0f} "
            f"| {step['down_kbit_s']:.0f} / {step['up_kbit_s']:.0f} | {step['server_memory_mb']:.0f} | {step['server_cpu_cores']:.2f} "
            f"| {step['foreign_cpu_pct']:.0f} | {step['lost']} | {'sí' if step['reliable'] else 'no'} |")


def write_report(path: Path, results: list[dict], options: argparse.Namespace) -> None:
    lines = [f"# Prueba de carga del {time.strftime('%d/%m/%Y a las %H:%M')}", "",
             f"Cifrado: {'no' if options.sin_cifrar else 'sí'} · {options.segundos:.0f} s de medida por escalón · límite: tick p95 de {TICK_MS} ms y movimiento p95 de {MOVE_MS} ms, sin desconexiones.", ""]
    for result in results:
        held, broke = limit_of(result["steps"])
        lines += [f"## {result['name']}", "",
                  f"**Aguanta {held} jugadores**" + (f"; con {broke}, no: {'; '.join(result['steps'][-1]['problems'])}." if broke else " (el límite no ha aparecido)."),
                  "" if not result["stopped"] else f"Parada antes de tiempo: {result['stopped']}.", "",
                  "| Bots | Tick p50 | p95 | p99 | máx | Ticks/s | Movimiento p50 / p95 | Ping p50 / p95 | Baja / sube kbit/s | Memoria MB | Núcleos | CPU ajena % | Perdidos | Fiable |",
                  "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|"]
        lines += [step_line(step) for step in result["steps"]]
        if result["steps"]:
            last = result["steps"][-1]
            seconds = last["seconds"]
            ticks = max(1, last["tick"]["ticks"])
            lines += ["", f"Con {last['bots']} bots, en qué se va el tick: "
                      + ", ".join(f"{phase} {share:.0f} %" for phase, share in sorted(last["tick"]["share_pct"].items(), key=lambda i: -i[1])) + ".", "",
                      "Sistemas más caros (ms por tick): "
                      + ", ".join(f"{name} {value / 1000 / ticks:.2f}" for name, value in top(last["server_counters"], "system.", ".update_us")) + ".", "",
                      f"Pases que el authserver negó a la primera: {last['tickets_refused']}.", "",
                      "Paquetes que más salen (por segundo): "
                      + ", ".join(f"{name} {value / seconds:.0f}" for name, value in top(last["server_counters"], "net.tx.packets.")) + "."]
        lines.append("")
    path.write_text("\n".join(lines), encoding="utf-8")


# --- The test ------------------------------------------------------------------------------

def port_in_use(port: int) -> bool:
    for kind in (socket.SOCK_STREAM, socket.SOCK_DGRAM):
        with closing(socket.socket(socket.AF_INET, kind)) as probe:
            try:
                probe.bind(("127.0.0.1", port))
            except OSError:
                return True
    return False


def prepare(realm: Realm, bots: int, password: str) -> None:
    print(f"Preparando {bots} cuentas y personajes...", flush=True)
    done = subprocess.run([realm.folder / "tf_loadbots.exe", "prepare", "--bots", str(bots), "--auth", f"https://127.0.0.1:{AUTH_PORT}", "--ramp", "50",
                           *(["--plain"] if realm.options.sin_cifrar else [])],
                          cwd=realm.folder, env={**os.environ, "TF_LOAD_PASSWORD": password}, capture_output=True, text=True, encoding="utf-8")
    if done.returncode:
        raise RuntimeError(f"no se han podido preparar los bots: {done.stderr[-500:]} {done.stdout[-500:]}")


def run_scenario(realm: Realm, name: str, crowd: bool, steps: list[int], places: list[dict], options: argparse.Namespace, password: str) -> dict:
    result = {"name": name, "steps": [], "stopped": ""}
    place_characters(realm, steps[-1], crowd, places)
    realm.start("worldserver", "server.started")
    time.sleep(3)  # the first ticks place the creatures
    bots = Bots(realm, steps[-1], crowd, options, password)
    try:
        for count in steps:
            step = run_step(realm, bots, count, options)
            result["steps"].append(step)
            tick = step["tick"]
            print(f"  {name}, {count} bots: tick p50 {tick['p50']:.1f} p95 {tick['p95']:.1f} p99 {tick['p99']:.1f} ms · "
                  f"movimiento p95 {step['move_ms']['p95']:.0f} ms · {step['down_kbit_s']:.0f} kbit/s · {step['server_memory_mb']:.0f} MB · "
                  f"perdidos {step['lost']}" + ("" if step["reliable"] else " · medida dudosa: los bots iban tarde o el PC estaba ocupado"), flush=True)
            if step["problems"]:
                break
    except LowMemory as low:
        result["stopped"] = str(low)
        print(f"  Paro: {low}", flush=True)
    finally:
        bots.stop()
        realm.kill("worldserver")
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description="Cuántos jugadores aguanta el worldserver.")
    parser.add_argument("--binarios", type=Path, required=True)
    parser.add_argument("--salida", type=Path, required=True)
    parser.add_argument("--escenario", choices=("repartidos", "juntos", "los-dos"), default="los-dos")
    parser.add_argument("--escalones", default="10,25,50,100,200")
    parser.add_argument("--segundos", type=float, default=5, help="de medida en cada escalón")
    parser.add_argument("--asentar", type=float, default=2, help="segundos de espera antes de medir")
    parser.add_argument("--espera", type=float, default=30, help="segundos, como mucho, que espera en cada escalón a que el ordenador se quede libre")
    parser.add_argument("--entradas-por-segundo", type=float, default=20)
    parser.add_argument("--hilos", type=int, default=4)
    parser.add_argument("--margen-mb", type=float, default=1000)
    parser.add_argument("--sin-cifrar", action="store_true")
    parser.add_argument("--campana", type=int, default=0, help="minutos hasta que suene la campana de las Brechas")
    options = parser.parse_args()
    normal_priority()
    steps = sorted({int(n) for n in options.escalones.split(",")})

    for port in (AUTH_PORT, WORLD_PORT):
        if port_in_use(port):
            print(f"El puerto {port} ya está en uso: ¿hay otra prueba en marcha?")
            return 2
    try:
        check_memory(options.margen_mb + 500)  # what the servers and the bots take
    except LowMemory as low:
        print(f"No empiezo: {low}.")
        return 3

    options.salida.mkdir(parents=True, exist_ok=True)
    realm = Realm(options.binarios.resolve(), options.salida.resolve() / "servidor", options)
    password = secrets.token_hex(12)
    results: list[dict] = []
    try:
        realm.write_config()
        places = realm.places()
        realm.start("authserver", "auth.listening")
        realm.start("worldserver", "server.started")
        prepare(realm, steps[-1], password)
        realm.kill("worldserver")
        copy_database(realm.characters_db, realm.clean_db)
        for name, crowd in (("Repartidos", False), ("Juntos", True)):
            if options.escenario in ("los-dos", name.lower()):
                results.append(run_scenario(realm, name, crowd, steps, places, options, password))
    finally:
        realm.stop()
        (options.salida / "resultado.json").write_text(json.dumps(results, indent=1, ensure_ascii=False), encoding="utf-8")
        write_report(options.salida / "informe.md", results, options)
    print(f"Informe: {options.salida / 'informe.md'}")
    return 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main())
