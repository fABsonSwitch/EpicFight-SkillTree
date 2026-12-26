"""Build the paired Bedrock packs locally from the supplied reference."""
import argparse
import json
from pathlib import Path
from zipfile import ZipFile
from import_reference import generate, OUT

RP = "dc27de32-72bf-4391-b54e-8c20572e9801"
BP = "1b7cbc62-ec35-4227-b12c-91f93ead3524"
VERSION = [1,0,0]


def packs(jar):
    generate(jar)
    root=OUT.parent/"packs"
    rp=root/"resource_packs/EpicFightSkillTree"
    bp=root/"behavior_packs/EpicFightSkillTree"

    def write(path, obj):
        path.parent.mkdir(exist_ok=True,parents=True)
        path.write_text(json.dumps(obj,indent=2)+"\n",encoding="utf-8")

    for path,kind,uid,mid in [
        (rp,"resources",RP,"736218c8-b274-4ac1-8752-7b9d6fce8bfd"),
        (bp,"data",BP,"85fa7205-f517-4125-afbd-b5e57f484298")]:
        manifest={"format_version":2,"header":{
            "name":"fABs' Epic Fight: Skill Trees",
            "description":"Ability Stones for Battleborn and Infernal Might",
            "uuid":uid,"version":VERSION,"min_engine_version":[1,21,90]},
            "modules":[{"type":kind,"uuid":mid,"version":VERSION}]}
        if kind=="data": manifest["dependencies"]=[{"uuid":RP,"version":VERSION}]
        write(path/"manifest.json",manifest)

    write(bp/"items/ability_stone.json",{"format_version":"1.21.90","minecraft:item":{
        "description":{"identifier":"epicskills:ability_stone","menu_category":{"category":"items"}},
        "components":{"minecraft:display_name":{"value":"item.epicskills.ability_stone"},
            "minecraft:icon":{"textures":{"default":"epicskills_ability_stone"}},
            "minecraft:max_stack_size":64,"minecraft:rarity":"rare"}}})
    write(rp/"textures/item_texture.json",{"resource_pack_name":"EpicFightSkillTree",
        "texture_name":"atlas.items","texture_data":{
            "epicskills_ability_stone":{"textures":"textures/items/epicskills/ability_stone"}}})
    (rp/"textures/items/epicskills").mkdir(parents=True,exist_ok=True)
    with ZipFile(jar) as z:
        icon=z.read("assets/epicskills/textures/item/ability_stone.png")
        (rp/"textures/items/epicskills/ability_stone.png").write_bytes(icon)
        artwork=(OUT.parent.parent/"icon.png").read_bytes()
        for pack in [rp,bp]: (pack/"pack_icon.png").write_bytes(artwork)
        for path in z.namelist():
            if not path.startswith("assets/epicskills/textures/gui/") or not path.endswith(".png"):
                continue
            out = rp / "textures/epicskills" / path.removeprefix("assets/epicskills/textures/gui/")
            out.parent.mkdir(exist_ok=True,parents=True)
            out.write_bytes(z.read(path))
        sounds = {}
        for name in ["hover","gain_ability_points"]:
            path="sounds/epicskills/"+name
            (rp/path).parent.mkdir(exist_ok=True,parents=True)
            (rp/(path+".ogg")).write_bytes(z.read("assets/epicskills/sounds/ui/"+name+".ogg"))
            sounds["epicskills.ui."+name]={"category":"ui","sounds":[path]}
        write(rp/"sounds/sound_definitions.json",{"format_version":"1.14.0","sound_definitions":sounds})
        lang=json.loads(z.read("assets/epicskills/lang/en_us.json"))
        write(rp/"texts/languages.json",["en_US"])
        (rp/"texts/en_US.lang").write_text("item.epicskills.ability_stone="+lang["item.epicskills.ability_stone"]+"\n")
    print(root)


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("jar",type=Path)
    packs(parser.parse_args().jar)
