"""Tests of the content checker: each rule catches its mistake, and the real content passes."""
import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import balance  # noqa: E402
import check  # noqa: E402
import items  # noqa: E402


def content(**parts):
    """A small, correct world; `parts` replaces some of its lists."""
    c = check.Content(data="does-not-exist", assets="does-not-exist")
    defaults = {
        "creature_rows": [
            {"entry": 2000, "name": "Perro de linde", "level_min": 9, "level_max": 12, "sprite_key": "mob.black_dog", "loot_id": 2000},
            {"entry": 5000, "name": "Mesonera", "level_min": 9, "level_max": 9, "sprite_key": "npc/vendor", "npc_flags": ["QUEST_GIVER", "VENDOR"], "vendor_entry": 5000},
        ],
        "item_rows": [{"entry": 2000, "item_class": 2, "item_subclass": 0, "buy_price": 40, "sell_price": 10, "icon_key": "icon.sword"},
                      {"entry": 2001, "item_class": 7, "buy_price": 8, "sell_price": 2, "icon_key": "icon.ore"}],
        "item_texts": {"2000": {"name": "Espada"}, "2001": {"name": "Mena"}},
        "spell_rows": [{"spell_id": 60000, "target_type": "ENEMY", "effects": [{"type": "SCHOOL_DAMAGE"}]}],
        "spell_texts": {"60000": {"name": "Mordisco"}},
        "talents": [], "trainers": [], "node_types": [], "node_rules": [], "recipes": [], "quests": [], "quest_texts": {},
        "loot_rows": [{"loot_id": 2000, "source": "CREATURE", "entries": [{"item": 2001, "chance": 50000}]}],
        "additions": [], "marks": {"town_20": {"inn"}},
        "vendors": [{"creature_entry": 5000, "items": [{"item_entry": 2001}, {"item_entry": 2000}]}],
        "spawns": {}, "zone_spawns": {"spawns": [{"entry": 2000, "zone": 20, "count": 5, "radius": 10, "respawn_s": 180}]},
        "proficiency": {}, "xp_to_next": {}, "icons": None, "sheets": None,
    }
    c.__dict__.update({**defaults, **parts})
    return c


def recipe(**fields):
    return {"recipe_id": 1, "result_item": 2000, "reagents": [{"item_id": 2001, "count": 2}], **fields}


QUEST = {"id": 22001, "quest_level": 10, "starter_npc": 5000, "ender_npc": 5000, "objectives": [{"type": "kill", "target": 2000, "count": 5}], "reward_xp": 100}
QUEST_TEXT = {"22001": {"title": "Perros", "details": "Muerden.", "objectives": "Caza 5.", "objective_texts": ["Perros cazados"]}}


class CheckTests(unittest.TestCase):
    def assertFinds(self, problems, text):
        self.assertTrue(any(text in p for p in problems), f"{text!r} not in {problems}")

    def test_a_correct_small_world_has_no_errors(self):
        c = content(quests=[QUEST], quest_texts=QUEST_TEXT)
        for rule in check.CHECKS:
            if rule not in (check.check_creature_levels, check.check_equipment):  # those want the whole game
                self.assertEqual(rule(c), [], rule.__name__)

    def test_duplicated_ids(self):
        self.assertFinds(check.check_duplicates(content(item_rows=[{"entry": 1}, {"entry": 1}])), "objeto 1: id repetido")

    def test_quests_only_ask_for_what_is_in_the_world(self):
        nobody = {"fixed": [{"entry": 5000, "anchor": {"place": "town_20", "mark": "inn"}}], "rules": []}
        self.assertFinds(check.check_quests(content(quests=[QUEST], quest_texts=QUEST_TEXT, spawns=nobody)), "la criatura 2000 no está en el mundo")
        place = {**QUEST, "objectives": [{"type": "explore", "place": "town_99"}]}
        self.assertFinds(check.check_quests(content(quests=[place], quest_texts=QUEST_TEXT)), "el lugar town_99 no existe")

    def test_spawns_point_at_places_and_marks_that_exist(self):
        spawns = {"fixed": [{"entry": 5000, "anchor": {"place": "town_20", "mark": "bank"}}, {"entry": 5000, "anchor": {"place": "town_99"}}]}
        self.assertFinds(check.check_spawns(content(spawns=spawns)), "town_20 no tiene la marca bank")
        self.assertFinds(check.check_spawns(content(spawns=spawns)), "el lugar town_99 no existe")

    def test_broken_references(self):
        creature = {"entry": 2000, "name": "Perro", "level_min": 1, "level_max": 1, "sprite_key": "mob.x"}
        self.assertFinds(check.check_creatures(content(creature_rows=[{**creature, "loot_id": 9}])), "loot_id 9 no existe")
        self.assertFinds(check.check_creatures(content(creature_rows=[{**creature, "spells": [{"spell_id": 9, "cooldown_ms": 1}]}])), "hechizo 9 no existe")
        self.assertFinds(check.check_creatures(content(creature_rows=[{**creature, "spells": [{"spell_id": 60000, "cooldown_ms": 1, "target": "self"}]}])), "apunta a los suyos")
        around = content(creature_rows=[{**creature, "spells": [{"spell_id": 60000, "cooldown_ms": 1}]}], spell_rows=[{"spell_id": 60000, "target_type": "SELF", "effects": []}])
        self.assertFinds(check.check_creatures(around), "es SELF y apunta a 'victim'")
        self.assertFinds(check.check_loot(content(loot_rows=[{"loot_id": 2000, "source": "CREATURE", "entries": [{"reference": 7, "chance": 1}]}])), "referencia 7")
        self.assertFinds(check.check_vendors(content(vendors=[{"creature_entry": 2000, "items": []}])), "no es vendedor")
        self.assertFinds(check.check_professions(content(recipes=[recipe(result_item=9)])), "objeto 9 no existe")
        self.assertFinds(check.check_professions(content(node_types=[{"node_type": 3, "loot": []}])), "nodo 3: no aparece")

    def test_spells_and_talents(self):
        def one(effect):
            return check.check_spells(content(spell_rows=[{"spell_id": 60000, "effects": [effect]}]))
        self.assertFinds(one({"type": "TRIGGER_SPELL", "trigger_spell_id": 5}), "lanza el hechizo 5")
        self.assertFinds(one({"type": "SUMMON"}), "todavía no hace")
        self.assertFalse(one({"type": "APPLY_AURA", "aura": "STEALTH"}))
        self.assertFinds(check.check_spells(content(spell_texts={})), "sin nombre")
        self.assertEqual(len(check.check_talents(content(proficiency={"classes": [{"class_id": 1}]}))), 18)

    def test_two_spells_of_a_class_cannot_share_the_name(self):
        def names(second, class_id=1):
            return check.check_spells(content(spells={1001: {"class_id": 1, "effects": []}, second: {"class_id": class_id, "effects": []}},
                                              spell_texts={"1001": {"name": "Corteza"}, str(second): {"name": "Corteza"}}))
        self.assertFinds(names(1100), "dos hechizos se llaman 'Corteza'")
        for fine in (names(2001, class_id=2), names(1910)):  # another class, the hidden effect of a talent
            self.assertFalse([p for p in fine if "se llaman" in p])

    def test_spawns_follow_the_zone(self):
        def spawn(**change):
            row = {"entry": 2000, "zone": 20, "count": 5, "radius": 10, "respawn_s": 180, **change}
            c = content(zone_spawns={"spawns": [row]})
            return check.check_spawns(c) + check.check_id_ranges(c)
        self.assertEqual(spawn(), [])
        self.assertFinds(spawn(zone=99), "la zona no existe")
        self.assertFinds(spawn(zone=22), "fuera de 17-26")
        self.assertFinds(spawn(zone=22), "no es del rango")
        self.assertFinds(spawn(count=0), "mayores que 0")

    def test_capitals_only_have_harmless_animals(self):
        def spawn(flags):
            rat = {"entry": 14, "name": "Rata", "level_min": 1, "level_max": 1, "sprite_key": "mob.plague_rat", "flags_extra": flags}
            return check.check_spawns(content(creature_rows=[rat], zone_spawns={"spawns": [{"entry": 14, "zone": 11, "count": 5, "radius": 10, "respawn_s": 180}]}))
        self.assertEqual(spawn(["CRITTER", "NO_XP", "NO_LOOT"]), [])
        self.assertFinds(spawn([]), "solo hay animales pacíficos")

    def test_what_a_boss_summons_gives_nothing(self):
        boss = {"entry": 3000, "name": "Jefe", "level_min": 12, "level_max": 12, "sprite_key": "mob.x", "script": "jefe"}
        summon = {"action": "summon", "entry": 3001, "group": "ratas"}
        script = {"phases": [{"timers": [{"at_ms": 1, "actions": [summon]}]}]}
        quiet = {"flags_extra": ["NO_XP", "NO_LOOT"]}

        def one(rat, scripts={"jefe": script}, quests=(), loot=()):
            rows = [boss, {"entry": 3001, "name": "Rata", "level_min": 12, "level_max": 12, "sprite_key": "mob.x", **rat}]
            return check.check_summoned(content(creature_rows=rows, scripts=scripts, quests=list(quests), loot_rows=list(loot)))
        self.assertEqual(one(quiet), [])
        self.assertFinds(one({}), "la invoca el guion jefe")
        self.assertFinds(one({"flags_extra": ["NO_XP"]}), "NO_LOOT")
        self.assertFinds(one({**quiet, "loot_id": 3001}), "loot_id")
        self.assertFinds(one({**quiet, "money_max": 5}), "monedas")
        self.assertFinds(one(quiet, loot=[{"loot_id": 3001, "source": "CREATURE", "entries": []}]), "tabla de botín 3001")
        self.assertFinds(one(quiet, quests=[{"id": 22001, "objectives": [{"type": "kill", "target": 3001, "count": 1}]}]), "misión 22001")
        self.assertEqual(one({}, scripts={"otro": script}), [])  # nobody uses that script

    def test_what_an_item_does_is_an_instant_spell_of_item(self):
        def one(**change):
            spell = {"spell_id": 100, "attributes": ["ITEM"], "effects": [{"type": "HEAL"}], **change}
            return check.check_item_effects(content(item_rows=[{"entry": 1, "use_effect_id": 1}, {"entry": 300, "use_effect_id": 100}], spell_rows=[spell]))
        self.assertEqual(one(), [])  # entry 1, the badge, is not a spell
        self.assertFinds(one(spell_id=101), "efecto de uso 100 no es un hechizo")
        self.assertFinds(one(spell_id=101), "ningún objeto lo usa")
        self.assertFinds(one(cast_time_ms=1500), "no es instantáneo")
        self.assertFinds(one(attributes=[]), "atributo ITEM")
        self.assertFinds(one(target_type="ENEMY"), "necesita un objetivo")

    def test_quests_and_their_texts_join_the_files_of_their_folder(self):
        with tempfile.TemporaryDirectory() as folder:
            base = Path(folder) / "s16_quests"
            for name, first, second in (("quests", {"quests": [QUEST]}, {"quests": [{**QUEST, "id": 22002}]}),
                                        ("texts.es-ES", {"quests": QUEST_TEXT}, {"quests": {"22002": QUEST_TEXT["22001"]}})):
                (base / name).mkdir(parents=True)
                (base / f"{name}.json").write_text(json.dumps(first), encoding="utf-8")
                (base / name / "zona.json").write_text(json.dumps(second), encoding="utf-8")
            c = check.Content(folder, folder)
            self.assertEqual([q["id"] for q in c.quests], [22001, 22002])
            self.assertEqual(sorted(c.quest_texts), ["22001", "22002"])

    def test_quests(self):
        def one(**change):
            return check.check_quests(content(quests=[{**QUEST, **change}], quest_texts=QUEST_TEXT))
        self.assertEqual(one(), [])
        self.assertFinds(one(starter_npc=2000), "no da misiones")
        self.assertFinds(one(prev_quest_id=5), "prev_quest_id 5")
        self.assertFinds(one(reward_items=[{"item": 9, "count": 1}]), "objeto 9 no existe")
        self.assertFinds(one(objectives=[{"type": "kill", "target": 9, "count": 1}]), "criatura 9 no existe")
        only_quest_item = content(quests=[{**QUEST, "objectives": [{"type": "collect", "target": 2000, "count": 1}]}], quest_texts=QUEST_TEXT, vendors=[])
        self.assertFinds(check.check_quests(only_quest_item), "no se consigue")
        self.assertFinds(check.check_quests(content(quests=[QUEST])), "faltan textos")

    def test_icons_only_when_there_is_a_folder(self):
        self.assertEqual(check.check_icons(content()), [])
        self.assertFinds(check.check_icons(content(icons={"icon.ore"})), "no hay icono icon.sword")

    def test_economy_leaks(self):
        self.assertFinds(check.check_economy(content(item_rows=[{"entry": 1, "buy_price": 4, "sell_price": 5}], vendors=[])), "más de lo que se compra")
        cheap = [{"creature_entry": 5000, "items": [{"item_entry": 2000, "buy_price": 5}]}]
        self.assertFinds(check.check_economy(content(vendors=cheap)), "un vendedor lo da por menos")
        self.assertEqual(check.check_economy(content(recipes=[recipe()])), [])  # 16 to make, sold for 10
        only_ore = [{"creature_entry": 5000, "items": [{"item_entry": 2001}]}]
        self.assertFinds(check.check_economy(content(vendors=only_ore, recipes=[recipe(reagents=[{"item_id": 2001, "count": 1}])])), "dinero infinito")

    def test_missing_levels_and_gear(self):
        self.assertFinds(check.check_creature_levels(content()), "Sello: no hay criaturas normales de nivel 13")
        classes = {"classes": [{"class_id": 1, "armor": [3], "weapons": [0]}]}
        self.assertFinds(check.check_equipment(content(proficiency=classes)), "clase 1, pecho: nada nuevo")

    def test_quest_gaps_are_not_errors(self):
        xp = {n: 1000 for n in range(1, 60)}
        self.assertFinds(check.quest_gaps(content(xp_to_next=xp)), "Sello, niveles 11-20")
        self.assertFinds(check.quest_gaps(content(xp_to_next=xp)), "zona 20")
        full = [{**QUEST, "id": 22001 + i, "quest_level": 15, "reward_xp": 4000} for i in range(2)]
        self.assertFalse(any("11-20" in g for g in check.quest_gaps(content(xp_to_next=xp, quests=full))))

    def test_a_zone_needs_enough_quests_of_each_side(self):
        few = [{**QUEST, "id": 22001 + i, "faction_side": "seal"} for i in range(39)]
        self.assertFinds(check.quest_gaps(content(quests=few)), "SEAL: 39 misiones de 40")
        enough = few + [{**QUEST, "id": 22099, "faction_side": "any"}]
        self.assertFalse(any("zona 20" in g for g in check.quest_gaps(content(quests=enough))))

    def test_files_of_a_folder_are_joined(self):
        with tempfile.TemporaryDirectory() as folder:
            base = Path(folder) / "s09_items"
            (base / "items").mkdir(parents=True)
            (base / "items.json").write_text(json.dumps({"items": [{"entry": 1}]}), encoding="utf-8")
            (base / "items" / "a.json").write_text(json.dumps({"items": [{"entry": 2000}]}), encoding="utf-8")
            self.assertEqual(sorted(check.Content(folder, folder).items), [1, 2000])


class RealContentTests(unittest.TestCase):
    def test_the_game_has_no_errors(self):
        self.assertEqual(check.find_errors(check.Content()), [])

    def test_the_generated_gear_is_up_to_date(self):
        stale = [path.name for path, text in items.outputs().items() if not path.exists() or path.read_text(encoding="utf-8") != text]
        self.assertEqual(stale, [], "run python tools/content/items.py")

    def test_every_class_wins_at_every_level_and_none_takes_double(self):
        results = {(c, level): balance.fight(c, level) for c in balance.CLASSES for level in range(1, 61)}
        self.assertEqual(balance.problems(results), [])


if __name__ == "__main__":
    unittest.main()
