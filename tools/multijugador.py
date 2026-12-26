"""Partida de prueba con tres clientes reales a la vez (S72 de
odd/tasks/calidad-del-juego.md). La lanza tools/jugar.ps1 -Multijugador, que
antes arranca los servidores de la partida:

    powershell -ExecutionPolicy Bypass -File tools/jugar.ps1 -Multijugador

A y B son del Sello y C del Velo. Cada cliente juega su parte del guion
(client/dev/group_player.gd) y espera a los demas con archivos en la carpeta
sync/. Aqui se abren los clientes, se prepara el nivel y el sitio de los
personajes en la base de datos de la partida cuando estan fuera del mundo, se
mide la memoria y se juntan los informes en report.json.

Con --guion loot (tools/jugar.ps1 -Botin) los tres son del Sello y se reparten el
botin (client/dev/loot_player.gd; los datos y el recuento, en partida_botin.py).

Con --guion social (jugar.ps1 -Social) solo juegan A y B: la hermandad, la
fama, la privacidad y los canales (client/dev/social_player.gd).
"""

from __future__ import annotations

import argparse
import ctypes
import json
import os
import sqlite3
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path

import partida_botin

ROOT = Path(__file__).resolve().parents[1]
ROLES = ("A", "B", "C")
PREPARER = "P"
# name, race, class. The first ability of A and C is free: it can always be used.
CHARACTERS = {"A": ("Aldara", 1, 2), "B": ("Bertran", 1, 7), "C": ("Corvak", 5, 6)}
ALLIES = {**CHARACTERS, "C": ("Clodia", 1, 1)}  # --guion loot

LEVEL = 12  # from 10 on there is PvP (05, decision 28)
NOVICE_LEVEL = 9
LOOT_LEVEL = 30  # the loot is what is tried: the creatures of a starting zone must be no trouble
# An open meadow of "Tierras Rasgadas" in the world of Worldgen.Seed 1347: far
# from its creatures, with 60 free tiles to the east and a graveyard near. If
# the world changes, the check zone_is_contested of the report says so.
CONTESTED = (2167.5, 2108.5)
OFFSETS = {"A": (0, 0), "B": (-5, 3), "C": (6, 0)}  # nobody's dot covers another's
# Who has to be out of the world for each place.
PLACES = {"loot": ROLES, "safe": ROLES, "contested": ROLES, "novice": ("B",), "social": ("A", "B")}
MONEY = 50_000  # copper: more than what a guild costs
TITLES = {"A": (1, 2)}  # one before the name and another after it

SMALLEST = (960, 540)  # the interface is drawn for this size (client/project.godot)
LARGEST = (1280, 720)
FRAME_TOP, FRAME_SIDE = 32, 8  # title bar and borders of a window
CLIENT_MB, SPARE_MB = 330, 400  # what each client takes from the free memory, and what is left for the rest


# --- The windows -------------------------------------------------------------

@dataclass
class Window:
    x: int
    y: int
    width: int
    height: int


def mosaic(x: int, y: int, width: int, height: int) -> list[Window]:
    """Inside of three windows in two columns and two rows, 16:9 like that of
    the normal game. If they do not fit they overlap, because the interface
    does not fit in less than SMALLEST."""
    cell_w, cell_h = width // 2, height // 2
    w = min(LARGEST[0], cell_w - 2 * FRAME_SIDE)
    h = min(LARGEST[1], cell_h - FRAME_TOP - FRAME_SIDE)
    w, h = min(w, h * 16 // 9), min(h, w * 9 // 16)
    if w < SMALLEST[0] or h < SMALLEST[1]:
        w, h = SMALLEST
        cell_w, cell_h = max(0, width - w - 2 * FRAME_SIDE), max(0, height - h - FRAME_TOP - FRAME_SIDE)
    return [Window(x + i * cell_w + FRAME_SIDE, y + j * cell_h + FRAME_TOP, w, h) for i, j in ((0, 0), (1, 0), (0, 1))]


def without_window(free_mb: float, none: bool = False) -> set[str]:
    """Who plays without a window: B if there is no memory for the three."""
    if none:
        return set(ROLES)
    return {"B"} if free_mb < 3 * CLIENT_MB + SPARE_MB else set()


def primary_work_area() -> tuple[int, int, int, int]:
    """Of the main monitor, in the coordinates of Godot: from the top left
    corner of all the monitors."""
    user32 = ctypes.windll.user32
    try:
        ctypes.windll.shcore.SetProcessDpiAwareness(2)
    except (AttributeError, OSError):
        pass
    rect = (ctypes.c_long * 4)()
    user32.SystemParametersInfoW(0x30, 0, rect, 0)  # SPI_GETWORKAREA
    left, top = user32.GetSystemMetrics(76), user32.GetSystemMetrics(77)  # SM_XVIRTUALSCREEN, SM_YVIRTUALSCREEN
    return rect[0] - left, rect[1] - top, rect[2] - rect[0], rect[3] - rect[1]


# --- Memory --------------------------------------------------------------------

class _MemoryStatus(ctypes.Structure):
    _fields_ = [("length", ctypes.c_ulong), ("load", ctypes.c_ulong)] + [
        (n, ctypes.c_ulonglong) for n in ("total", "free", "total_page", "free_page", "total_virtual", "free_virtual", "extended")]


class _ProcessMemory(ctypes.Structure):
    _fields_ = [("cb", ctypes.c_ulong), ("faults", ctypes.c_ulong)] + [
        (n, ctypes.c_size_t) for n in ("peak", "now", "a", "b", "c", "d", "private", "peak_private")]


def free_memory_mb() -> float:
    status = _MemoryStatus(length=ctypes.sizeof(_MemoryStatus))
    ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status))
    return status.free / 2**20


def peak_memory_mb(process: subprocess.Popen) -> dict:
    counters = _ProcessMemory(cb=ctypes.sizeof(_ProcessMemory))
    handle = ctypes.c_void_p(int(process._handle))
    if not ctypes.windll.psapi.GetProcessMemoryInfo(handle, ctypes.byref(counters), counters.cb):
        return {}
    return {"peak_mb": round(counters.peak / 2**20), "peak_private_mb": round(counters.peak_private / 2**20)}


# --- Waiting for each other (the same files as client/dev/party_sync.gd) ---------

class Sync:
    def __init__(self, folder: Path):
        self.folder = folder
        folder.mkdir(parents=True, exist_ok=True)

    def _path(self, step: str, role: str) -> Path:
        return self.folder / f"{step}.{role}.json"

    def has(self, step: str, role: str) -> bool:
        return self._path(step, role).exists()

    def post(self, step: str, role: str, data: dict | None = None) -> None:
        path = self._path(step, role)
        temporary = path.with_name(path.name + ".tmp")
        temporary.write_text(json.dumps(data or {}), encoding="utf-8")
        os.replace(temporary, path)


def next_place(sync: Sync) -> str | None:
    """The place that everybody who has to be out is waiting for."""
    for place, roles in PLACES.items():
        if not sync.has(f"placed_{place}", PREPARER) and any(sync.has(f"out_{place}", r) for r in roles) \
                and all(sync.has(f"out_{place}", r) or sync.has("gone", r) for r in roles):
            return place
    return None


# --- Level and place of the characters ---------------------------------------------

class StillOnline(Exception):
    pass


def prepare(database: Path, names: dict[str, str], place: str, who: list[str] | None = None, patience: float = 20.0) -> None:
    """Writes the level and the position of the characters, in the database of
    this game and only once the server has saved them as out of the world."""
    roles = [r for r in PLACES[place] if who is None or r in who]
    marks = ",".join("?" * len(roles))
    db = sqlite3.connect(database, timeout=10, isolation_level=None)
    try:
        until = time.monotonic() + patience
        while True:
            db.execute("BEGIN IMMEDIATE")
            online = db.execute(f"SELECT name FROM characters WHERE online <> 0 AND name IN ({marks})",
                                [names[r] for r in roles]).fetchall()
            if not online:
                break
            db.execute("ROLLBACK")
            if time.monotonic() > until:
                raise StillOnline(", ".join(n for n, in online))
            time.sleep(0.1)
        if place == "novice":
            db.execute("UPDATE characters SET level = ? WHERE name = ?", (NOVICE_LEVEL, names["B"]))
        else:
            center = CONTESTED
            if place in ("safe", "loot", "social"):  # the starting zone of A
                center = db.execute("SELECT position_x, position_y FROM characters WHERE name = ?", (names["A"],)).fetchone()
            for r in roles:
                db.execute("UPDATE characters SET level = ?, map_id = 0, position_x = ?, position_y = ? WHERE name = ?",
                           (LOOT_LEVEL if place == "loot" else LEVEL, center[0] + OFFSETS[r][0], center[1] + OFFSETS[r][1], names[r]))
        if place == "social":
            for r in roles:
                guid, = db.execute("SELECT guid FROM characters WHERE name = ?", (names[r],)).fetchone()
                db.execute("INSERT OR REPLACE INTO character_money (character_guid, money) VALUES (?, ?)", (guid, MONEY))
                for title in TITLES.get(r, ()):
                    db.execute("INSERT OR IGNORE INTO character_title (character_guid, title_id, earned_at, source_ref) VALUES (?, ?, 0, 'gm')", (guid, title))
        # Without this row they enter with all the health of their new level (03).
        db.execute(f"DELETE FROM character_stats WHERE guid IN (SELECT guid FROM characters WHERE name IN ({marks}))",
                   [names[r] for r in roles])
        db.execute("COMMIT")
    finally:
        db.close()


# --- What colour each creature must be (S68) -----------------------------------------

def read_templates() -> list[dict]:
    path = ROOT / "server/data/s08_creatures/creature_templates.json"
    files = [path, *sorted(path.with_suffix("").glob("*.json"))]
    return [t for file in files for t in json.loads(file.read_text(encoding="utf-8"))["templates"]]


def creature_tones(templates: list[dict]) -> dict:
    """entry -> {faction of who looks: red, yellow or green}."""
    def tone(template: dict, mine: str) -> str:
        faction = template["faction"]
        if faction in ("SEAL", "VEIL"):
            return "green" if faction == mine else "red"
        if faction == "HOSTILE":
            return "red"
        return "green" if template.get("npc_flags") else "yellow"
    return {str(t["entry"]): {"1": tone(t, "SEAL"), "2": tone(t, "VEIL")} for t in templates}


# --- The report ------------------------------------------------------------------

STEPS = {1: "Zona inicial, dos aliados", 2: "Enemigos donde no hay JcJ", 3: "Los tres en la zona en disputa",
         4: "Uno anda y los demas lo ven", 5: "Combate, muerte y resurreccion", 6: "Aliados en la zona en disputa",
         7: "Novato, alejarse y desconectarse"}
LOOT_STEPS = {1: "Grupo de tres", 2: "Necesidad gana a codicia", 3: "Nadie contesta", 4: "Gana quien se ha ido",
              5: "Vuelve a tiempo", 6: "Maestro despojador", 7: "Libre", 8: "Por turnos, y sale del grupo"}
SOCIAL_STEPS = {1: "Fundar la hermandad e invitar", 2: "Mensaje, rangos y permisos", 3: "Chat y canales", 4: "Privacidad",
                5: "Titulos, reputacion, clasificaciones y estadisticas", 6: "Salir y volver", 7: "Expulsar, ceder el mando y disolver"}


def join_reports(reports: dict[str, dict | None], memory: dict) -> dict:
    checks = [c for role in reports for c in (reports[role] or {}).get("checks", [])]
    checks.sort(key=lambda c: c["step"])
    return {"results": {r: (reports.get(r) or {}).get("result", "no_report") for r in reports},
            "totals": {"yes": sum(c["ok"] is True for c in checks), "no": sum(c["ok"] is False for c in checks),
                       "not_checked": sum(c["ok"] is None for c in checks)},
            "memory": memory, "checks": checks}


def unfinished(report: dict) -> list[str]:
    """Who did not get to the end: without it, the game is not valid."""
    return [f"FALLO: el cliente {role} no ha terminado ({result})"
            for role, result in report["results"].items() if result != "done"]


def print_report(report: dict, steps: dict[int, str] = STEPS) -> None:
    for number, title in steps.items():
        checks = [c for c in report["checks"] if c["step"] == number]
        good = sum(c["ok"] is True for c in checks)
        print(f"{number}. {title}: {good} de {len(checks)} se cumplen")
        for c in checks:
            if c["ok"] is not True:
                print(f"     {'NO SE CUMPLE' if c['ok'] is False else 'sin comprobar'}  {c['spec']} {c['role']} {c['check']}")


# --- The game -------------------------------------------------------------------------

def characters_of(script: str) -> dict:
    return ALLIES if script == "loot" else CHARACTERS


def start_client(args, role: str, window: Window | None, sync: Sync) -> subprocess.Popen:
    out = args.salida / role
    out.mkdir(parents=True, exist_ok=True)
    name, race, klass = characters_of(args.guion)[role]
    command = [args.godot, "--path", str(args.project)]
    command += ["--headless"] if window is None else ["--resolution", f"{window.width}x{window.height}"]
    command += ["--", f"--auth={args.auth}", "--mute", f"--play={args.segundos}", f"--play-out={out}", f"--play-mode={args.guion}",
                f"--play-account=multi{role.lower()}", f"--play-character={name}:{race}:{klass}", f"--play-role={role}",
                f"--play-sync={sync.folder}", f"--play-attack={args.ataque}", f"--quit-after={args.segundos}"]
    if window is not None:
        command.append(f"--window-position={window.x},{window.y}")
    # Its own settings, logs and chunk cache. The password goes in TF_PASSWORD.
    appdata = out / "appdata"
    appdata.mkdir(exist_ok=True)
    with open(out / "client.log", "wb") as log:
        return subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                                env={**os.environ, "APPDATA": str(appdata)})


def play(args) -> int:
    social = args.guion == "social"
    roles = ("A", "B") if social else ROLES
    sync = Sync(args.salida / "sync")
    sync.post("creatures", PREPARER, creature_tones(read_templates()))
    sync.post("with_loot", PREPARER, {"entries": [t["entry"] for t in read_templates() if t.get("loot_id", 0)]})
    names = {r: characters_of(args.guion)[r][0] for r in roles}
    free_before = free_memory_mb()
    hidden = without_window(free_before, args.sin_ventana)
    if hidden and not args.sin_ventana:
        print(f"Hay {free_before:.0f} MB libres: B juega sin ventana, asi que no deja capturas.")
    windows = mosaic(*primary_work_area())
    clients: dict[str, subprocess.Popen] = {}
    memory = {"free_before_mb": round(free_before), "free_least_mb": round(free_before), "without_window": sorted(hidden), "clients": {}}
    try:
        for role, window in zip(roles, windows):
            clients[role] = start_client(args, role, None if role in hidden else window, sync)
        until = time.monotonic() + args.segundos + 30
        while any(c.poll() is None for c in clients.values()) and time.monotonic() < until:
            memory["free_least_mb"] = min(memory["free_least_mb"], round(free_memory_mb()))
            for role, client in clients.items():
                if client.poll() is None:
                    memory["clients"][role] = peak_memory_mb(client) or memory["clients"].get(role, {})
                elif not sync.has("gone", role):
                    print(f"FALLO: el cliente {role} se ha cerrado (codigo {client.returncode})")
                    sync.post("gone", role)
            place = next_place(sync)
            if place:
                try:
                    prepare(args.personajes, names, place, [r for r in roles if sync.has(f"out_{place}", r)])
                    print(f"Personajes preparados: {place}")
                    sync.post(f"placed_{place}", PREPARER)
                except (StillOnline, sqlite3.Error) as error:
                    print(f"FALLO: no se pueden preparar los personajes ({place}): {error!r}")
                    sync.post(f"placed_{place}", PREPARER, {"error": repr(error)})
            time.sleep(0.2)
    finally:
        for client in clients.values():
            if client.poll() is None:
                client.kill()
                client.wait()
    reports: dict[str, dict | None] = {}
    for role in roles:
        path = args.salida / role / "report.json"
        reports[role] = json.loads(path.read_text(encoding="utf-8")) if path.exists() else None
    report = join_reports(reports, memory)
    counted = True
    if args.guion == "loot":
        saved = partida_botin.wait_until_saved(args.personajes)
        report["loot"] = partida_botin.count(args.personajes, args.salida / "worldserver.log")
        counted = saved and report["loot"]["dropped"] == report["loot"]["all"] > 0
    (args.salida / "report.json").write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
    print_report(report, {"loot": LOOT_STEPS, "social": SOCIAL_STEPS}.get(args.guion, STEPS))
    for line in unfinished(report):
        print(line)
    if "loot" in report:
        print(f"Objetos buenos: {report['loot']}: " + ("ninguno perdido ni repetido" if counted else "FALLO: no cuadran"))
    totals = report["totals"]
    print(f"{totals['yes']} comprobaciones se cumplen, {totals['no']} no y {totals['not_checked']} quedan sin comprobar")
    print("Memoria: " + ", ".join(f"{r} {m.get('peak_mb', '?')} MB" for r, m in memory["clients"].items())
          + f"; libre, {memory['free_before_mb']} MB antes y {memory['free_least_mb']} MB como minimo")
    ended = counted and not unfinished(report) and all(c.returncode == 0 for c in clients.values())
    return 0 if ended else 1


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--godot", required=True)
    parser.add_argument("--project", type=Path, default=ROOT / "client")
    parser.add_argument("--auth", required=True, help="direccion del authserver de la partida")
    parser.add_argument("--personajes", type=Path, required=True, help="base de datos de personajes de la partida")
    parser.add_argument("--salida", type=Path, required=True)
    parser.add_argument("--segundos", type=int, default=900, help="limite de la partida entera")
    parser.add_argument("--guion", choices=["group", "loot", "social"], default="group")
    parser.add_argument("--ataque", choices=["click", "protocol"], default="click")
    parser.add_argument("--sin-ventana", action="store_true")
    args = parser.parse_args()
    if not os.environ.get("TF_PASSWORD"):
        parser.error("falta la variable de entorno TF_PASSWORD")
    return play(args)


if __name__ == "__main__":
    sys.exit(main())
