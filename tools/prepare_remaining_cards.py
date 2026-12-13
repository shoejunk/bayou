#!/usr/bin/env python3
"""Build an isolated schema-17 Seelie/Blackthorn catalog from a read-only snapshot."""
import argparse
from collections import Counter
from contextlib import closing
from pathlib import Path
import sqlite3
from struct import pack


def ability(label, kind, radius=1, strength=1, *, summon="", traits=()):
    """A single-state ABD1 object, matching ability_data::write in activated_ability_data.hpp."""
    def string(value):
        data = value.encode()
        return pack(">I", len(data)) + data

    fields = b"".join(pack(">?i", True, value) for value in (radius, strength, 1))
    filters = pack(">?", bool(traits))
    if traits:
        filters += pack(">I", len(traits)) + b"".join(map(string, traits))
    return (b"ABD1" + string(label) + string(kind) + fields + filters + b"\0" +
            string(summon) + pack(">iIii", 0, 1, 0, 0) + string(label))


# Slots 0 and 1 are mutually exclusive for these cards. Never edit a shared
# object in place (in particular, Prince Vesper still references Command).
ABILITIES = {
    "Sylvan Enchantress": ("Fading Glamour", "weaken", 1, 1),
    "Thaeron Baelstone": ("Rally", "power boost", 1, 1),
    "Ashenfang": ("Blight", "corrupt the ground", 1, 1),
    "Fizzlewick Gearwright": ("Workshop", "area heal", 2, 1),
    "Lumber Automaton": ("Self Repair", "area heal", 0, 1),
    "Remy Croche": ("Sic Gearjaw", "summon", 1, 1),
    "Black Powder Keg": ("Detonate", "blast", 1, 2),
    "Gilded Cage": ("Lockdown", "silence", 2, 1),
}

PASSIVES = {
    "Thorn Griffin": "Dive Attack",
    "Lady Mirrorglace": "Rescue",
    "Glimmer Stag": "Reveal",
    "Heartwood": "Shelter",
    "Blackthorn Lumberjack": "Timber",
    "Mog": "Berserk",
    "Braun Stonefist": "Bristle",
    "Clockwork Guardian": "Intercept",
    "Gearjaw": "Bind",
}


def action(name, reach=1, *, pattern="omni", minimum=1, move=False,
           damage=0, heal=0, push=0, pull=False, filters=(), **options):
    values = dict(name=name, kind="slide" if move else "ranged", pattern=pattern,
                  min_range=minimum, max_range=reach, damage=damage, heal=heal,
                  can_move=int(move), can_attack=1, push=push, pull=int(pull),
                  state=0, next_state=0, pass_through=0, line_of_sight=0,
                  status_turns=0, cooldown_turns=0, control=0, repeat=0,
                  infest="", lifedrain=0, slow=0)
    values.update(options)
    return values, filters


# A drag picks one profile. In particular, repairing an ally must not also
# provide a second way to walk to an empty square.
repair = action("Mechanical Repair", heal=2, filters=("construct",))
ACTIONS = [
    # title, slot, previous library name (None adds), display name, definition
    ("Heartwood Sister", 1, None, "Regrowth", action("Regrowth", 2, heal=2)),
    ("Quinberry Lark", 2, None, "Binding Song",
     action("Binding Song", 3, pattern="ortho", filters=("@rooted",))),
    ("Lady Mirrorglace", 0, "QueenMoveD1R2", "Mirror Step",
     action("Mirror Step", 2, move=True, pass_through=1, can_attack=0)),
    ("Lady Mirrorglace", 1, "QueenHexD1R2", "Shattering Reflection",
     action("Shattering Reflection", 2, damage=1, status_turns=2)),
    ("Marrowind", 1, "KingMove1", "Old Growth",
     action("Old Growth", pattern="diag", move=True, damage=1, push=2)),
    ("Sun Sprite", 2, None, "Solar Spark", action("Solar Spark", 2, damage=1)),
    ("Mossy Giant", 1, "KingAttack1", "Stonefist",
     action("Stonefist", pattern="diag", move=True, damage=1)),
    ("Mossy Giant", 2, None, "Boulder Toss",
     action("Boulder Toss", 3, minimum=2, pattern="diag", damage=1)),
    ("Fairy Ring", 0, "RangedHeal2R1", "Enchanted Circle",
     action("Enchanted Circle", heal=2, filters=("@purify",))),
    ("Blackthorn Debt Collector", 1, None, "Asset Seizure",
     action("Asset Seizure", 2, minimum=2, pattern="ortho", pull=True)),
    ("Blackthorn Alchemist", 2, None, "Acid Flask", action("Acid Flask", 2, minimum=2, damage=1)),
    ("Grask", 2, None, "Hook and Haul",
     action("Hook and Haul", 3, minimum=2, pattern="diag", damage=1, pull=True)),
    ("Goblin Ambusher", 1, "GhostQueenMove0", "Sneak Around",
     action("Long Sneak", 7, minimum=2, move=True, can_attack=0, pass_through=1, state=1, next_state=1)),
    ("Fizzlewick Gearwright", 1, "KingHealConstruct2", "Repair", repair),
    ("Lumber Automaton", 1, "KingHealConstruct2", "Maintenance", repair),
    ("Clockwork Guardian", 1, "KingHealConstruct2", "Guard Repair", repair),
    ("Gearjaw", 1, "KingHealConstruct2", "Rebuild", repair),
    ("Camp Physician", 1, "RangedHeal2R1", "Field Dressing",
     action("Field Dressing", 2, heal=2, filters=("@purify",))),
    ("Blackthorn Engineer", 1, "KingHealConstruct2", "Repair",
     action("Repair Crew", 2, heal=2, filters=("construct",))),
]

# These five already have a distinct, working kit. Check it before signing off.
RETAIN = {
    "Sylvan Champion": ("card_passives", "bodyguard"),
    "Blackthorn Foreman": ("card_activated_abilities", "Blackthorn Foreman Ability"),
    "Grove Sister": ("card_passives", "trail"),
    "Goblin Sharpshooter": ("card_activated_abilities", "Goblin Sharpshooter Ability"),
    "Victor Greyshard": ("card_passives", "relentless"),
}


def snapshot(db):
    tables = db.execute("SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%'")
    return {name: Counter(db.execute('SELECT * FROM "' + name.replace('"', '""') + '"'))
            for (name,) in tables}


def update(db):
    expected = snapshot(db)

    def replace(table, keys, rows, previous=()):
        """Require the expected prior rows or a completely applied change."""
        old = Counter(row for row in expected[table] if keys(row))
        if old == Counter(rows):
            return
        if old != Counter(previous):
            raise ValueError(f"Unexpected {table} baseline for {rows}: {old}")
        for row in previous:
            columns = [c[1] for c in db.execute(f"PRAGMA table_info({table})")]
            db.execute(f"DELETE FROM {table} WHERE " + " AND ".join(c + "=?" for c in columns), row)
        for row in rows:
            db.execute(f"INSERT INTO {table} VALUES (" + ",".join("?" for _ in row) + ")", row)
        expected[table] -= old
        expected[table].update(rows)

    for title, (table, value) in RETAIN.items():
        if not any(row[0] == title and row[-1] == value for row in expected[table]):
            raise ValueError(f"Missing previously assigned {value} on {title}")

    for title, passive in PASSIVES.items():
        replace("card_passives", lambda r: r[0] == title and r[1].lower() == passive.lower(),
                [(title, passive)])

    for title, spec in ABILITIES.items():
        label = spec[0]
        definition = ability(*spec, summon="Gearjaw" if label == "Sic Gearjaw" else "",
                             traits=("mechanical",) if label == "Workshop" else ())
        replace("activated_abilities", lambda r: r[0] == label, [(label, definition)])
        previous = [(title, 0, title + " Ability")] if title in ("Thaeron Baelstone", "Fizzlewick Gearwright") else []
        replace("card_activated_abilities", lambda r: r[0] == title,
                [(title, int(label == "Detonate"), label)], previous)

    columns = [c[1] for c in db.execute("PRAGMA table_info(actions)")]
    for title, index, old, display, (values, filters) in ACTIONS:
        name = values["name"]
        if set(columns) != values.keys():
            raise ValueError("Unexpected actions schema")
        replace("actions", lambda r: r[0] == name, [tuple(values[c] for c in columns)])
        replace("action_target_filters", lambda r: r[0] == name,
                [(name, i, value) for i, value in enumerate(filters)])
        old_display = "Self-Repair" if title == "Clockwork Guardian" else display
        replace("card_actions", lambda r: r[0] == title and r[2] == index,
                [(title, name, index, display)], [(title, old, index, old_display)] if old else [])

    titles = set(ABILITIES) | set(PASSIVES) | {row[0] for row in ACTIONS} | set(RETAIN)
    if len(titles) != 34 or snapshot(db) != expected:
        raise ValueError("Unexpected roster or unrelated catalog changes")
    if db.execute("PRAGMA integrity_check").fetchall() != [("ok",)] or db.execute("PRAGMA foreign_key_check").fetchall():
        raise ValueError("Catalog integrity or foreign key error")
    print(f"{len(titles)} reviewed, {len(titles)-len(RETAIN)} revised, {len(expected)} tables checked")


def prepare(source, output):
    with closing(sqlite3.connect(source.resolve(strict=True).as_uri() + "?mode=ro", uri=True)) as before:
        with output.open("xb"):
            pass
        try:
            with closing(sqlite3.connect(output)) as db:
                before.backup(db)
                db.execute("PRAGMA foreign_keys=ON")
                with db:
                    update(db)
        except Exception:
            output.unlink()
            raise


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    prepare(args.source, args.output)
