"""Build the skill graph from the exact local NeoForge release. Do not redistribute the input."""
from pathlib import Path
import argparse
import hashlib
import json
import zipfile

HASH = "6943cb5ebc50d34a929bf937f87795e72899caad5d6041a6bd79a6d2d6515dc7"
OUT = Path(__file__).resolve().parents[1] / "build/generated"
PAGES = ["battleborn", "infernal_might"]


def generate(jar):
    if hashlib.sha256(jar.read_bytes()).hexdigest() != HASH:
        raise ValueError("Expected Epic Fight: Skill Tree 21.3.3 for Minecraft 1.21.1")
    with zipfile.ZipFile(jar) as z:
        def data(path):
            return json.loads(z.read("data/epicskills/" + path + ".json"))
        lang = json.loads(z.read("assets/epicskills/lang/en_us.json"))
        lines = ["#pragma once", "namespace trees {", "inline constexpr Page pages[] = {"]
        for page in PAGES:
            tree = data("epicskills/tree/" + page)
            assert not tree["hidden"]
            assert tree.get("conditions", {}) == ({"location": {"dimension": "minecraft:the_nether"}} if tree["locked"] else {})
            rgb = sum(c << (16-8*i) for i,c in enumerate(tree["menu_color"]))
            lines.append("  {%s,%s,%s,%#x}," % (json.dumps(lang["skill_tree.epicskills."+page]),
                          json.dumps(lang.get(tree.get("unlock_tip"), "")), json.dumps(tree["locked"]), rgb))
        lines.extend(["};", "inline constexpr Node nodes[] = {"])
        canonical = {}
        edges = []
        byPage = {}
        for index, page in enumerate(PAGES):
            for n in data("epicskills/entry/" + page)["nodes"]:
                skill = n["skill"]
                parents = sum(1 << canonical[page,p["skill"]] for p in n.get("parents", []))
                x,y = n["position_in_screen"]
                idx = len(canonical)
                original = canonical[n["import"].split(":")[1],skill] if "import" in n else idx
                for p in n.get("parents", []):
                    parent = byPage[page,p["skill"]]
                    controls = p.get("control_points", [[x,parent[2]]])
                    path = [(parent[1],parent[2]),*controls,(x,y)]
                    for a,b in zip(path,path[1:]):
                        if a[0] != b[0] and a[1] != b[1]:
                            raise ValueError("Unexpected diagonal path")
                        if tuple(a) != tuple(b):
                            edges.append((index,parent[0],*a,*b))
                byPage[page,skill] = (canonical.get((page,skill),original),x,y)
                canonical[page,skill] = original
                assert not n["hidden"] and not n.get("custom_condition")
                if "conditions" in n:
                    assert n["conditions"] == {"type_specific":{"type":"minecraft:player","stats":[
                        {"type":"minecraft:killed","stat":"minecraft:ender_dragon","value":{"min":1}}]}}
                lines.append('  {%s,%s,%d,%d,%d,%d,%d,%d,%s},' % (json.dumps(skill),
                    json.dumps(lang.get(n.get("unlock_tip"), "")), index, x,y, n["ability_points"], parents,
                    original, json.dumps("conditions" in n)))
        lines.extend(["};", "struct Edge { int page, parent, x1, y1, x2, y2; };",
                      "inline constexpr Edge edges[] = {"])
        lines.extend("  {%d,%d,%d,%d,%d,%d}," % e for e in edges)
        lines.extend(["};", "inline constexpr std::string_view stoneSources[] = {"])
        sources = data("tags/entity_types/ability_stone_dropper")["values"]
        lines.extend("  " + json.dumps(id) + "," for id in sources)
        conditions = data("loot_modifiers/abiliity_stone_loot_modifier")["conditions"]
        assert conditions[1]["condition"] == "minecraft:killed_by_player"
        lines.extend(["};",f"inline constexpr float stoneChance = {conditions[0]['chance']}f;", "}"])
        assert len(canonical) == 24 and len(set(canonical.values())) == 23 and len(sources) == 21
        OUT.mkdir(parents=True, exist_ok=True)
        header=OUT/"graph.h"
        contents="\n".join(lines)+"\n"
        if not header.exists() or header.read_text(encoding="utf-8")!=contents:
            header.write_text(contents,encoding="utf-8")
        print("Imported 2 trees, 24 nodes, 23 distinct skills and 21 stone sources")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("jar", type=Path)
    generate(parser.parse_args().jar)
