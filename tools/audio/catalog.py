"""The list of every sound of the game (catalog.txt), read once for everybody."""
import dataclasses
from pathlib import Path

HERE = Path(__file__).resolve().parent
CREATURE = {"alert": "te ve", "attack": "ataca", "hurt": "le duele", "death": "muere"}
PERSON = {"attack": "ataca", "hurt": "le duele", "death": "muere", "laugh": "se ríe"}


@dataclasses.dataclass(frozen=True)
class Entry:
    id: str
    family: str
    title: str  # of the family
    when: str
    seconds: float
    character: str
    exists: bool
    loop: bool


def read(path=HERE / "catalog.txt"):
    entries, family, title = [], "", ""
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = line.strip()
        if line.startswith("## "):
            family, title = (part.strip() for part in line[3:].split("|"))
        elif line and not line.startswith("#"):
            parts = [part.strip() for part in line.split("|")]
            if len(parts) != 4:
                raise ValueError("catalog.txt:%d: hacen falta 4 campos" % number)
            name, when, seconds, character = parts
            loop = character.endswith("@bucle")
            character = character.removesuffix("@bucle").strip()
            many = {"!": CREATURE, "?": PERSON}.get(name[0])
            if many:
                for what, text in many.items():
                    entries.append(Entry("%s_%s" % (name[1:], what), family, title, "%s: %s" % (when, text), float(seconds), character, False, False))
            else:
                entries.append(Entry(name.lstrip("+"), family, title, when, float(seconds), character, name[0] == "+", loop))
    seen = [e.id for e in entries]
    twice = {i for i in seen if seen.count(i) > 1}
    if twice:
        raise ValueError("repetidos en catalog.txt: %s" % ", ".join(sorted(twice)))
    return entries
