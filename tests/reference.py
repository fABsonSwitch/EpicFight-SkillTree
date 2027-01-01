"""Audit the built packs and skill names against local references."""
from pathlib import Path
import argparse
import hashlib
import json
import re
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
NATIVE = "fABsEpicFightSkillTree/"
BP = NATIVE + "behavior_packs/EpicFightSkillTree/"
RP = NATIVE + "resource_packs/EpicFightSkillTree/"


def api_fields(header):
    code = re.sub(r"//[^\n]*", "", header)
    body = code.split("struct EpicFightApi {", 1)[1].split("};", 1)[0]
    return [re.sub(r"\s+", "", field) for field in body.split(";") if field.strip()]


def audit(jar,core):
    archive = ROOT / "build/EpicFightSkillTree-client-windows-x64.zip"
    checksum = archive.with_suffix(".zip.sha256").read_text().split()[0]
    assert checksum == hashlib.sha256(archive.read_bytes()).hexdigest()
    required = api_fields((ROOT/"src/EpicFightApi.h").read_text())
    provided = api_fields((core/"src/EpicFightApi.h").read_text())
    assert required and provided[:len(required)] == required, "Epic Fight progression API v1 changed"
    with ZipFile(jar) as source, ZipFile(archive) as z:
        assert not z.testzip()
        assert all(name.startswith(NATIVE) for name in z.namelist())
        import tomllib
        lip = tomllib.loads((ROOT/"lip.toml").read_text(encoding="utf-8"))
        client = lip["variants"][""][0]
        assert client["deps"]["github.com/fABsonSwitch/EpicFight"] == ">=1.0.3"
        assert client["assets"][0]["place"] == [{"src":NATIVE,"dest":"mods/"+NATIVE}]
        assert "mods/"+NATIVE+"config/" in client["preserve"]
        assert not any(path.startswith(NATIVE+"config/") for path in z.namelist())
        assert client["assets"][0]["urls"][0].replace("{{version}}",lip["version"]).endswith(
            "/releases/download/v"+lip["version"]+"/"+archive.name)
        assert all(not name.endswith((".jar",".class",".pdb",".py")) for name in z.namelist())
        native=json.loads(z.read(NATIVE+"manifest.json"))
        assert native["name"]=="fABsEpicFightSkillTree"
        assert native["dependencies"]==[{"name":"fABsEpicFight"}]
        assert z.read(NATIVE+native["entry"]) == (ROOT/"bin"/native["name"]/native["entry"]).read_bytes()
        bp=json.loads(z.read(BP+"manifest.json"))
        rp=json.loads(z.read(RP+"manifest.json"))
        assert bp["dependencies"]==[{"uuid":rp["header"]["uuid"],"version":rp["header"]["version"]}]
        assert native["version"] == lip["version"] and bp["header"]["version"]==rp["header"]["version"]==[1,0,1]
        for doc in ("LICENSE","NOTICE.txt","Template-CC0.txt"):
            assert z.read(NATIVE+doc)==(ROOT/doc).read_bytes()
        assert not any(path.endswith(".mcfunction") for path in z.namelist())
        artwork=(ROOT/"icon.png").read_bytes()
        assert native["modmenu"]["name"]==bp["header"]["name"]==rp["header"]["name"]
        assert native["modmenu"]["icon"]=="icon.png"
        for path in (NATIVE+"icon.png",BP+"pack_icon.png",RP+"pack_icon.png"):
            assert z.read(path)==artwork, path
        assert not any(name.endswith("banner.png") for name in z.namelist())
        item=json.loads(z.read(BP+"items/ability_stone.json"))["minecraft:item"]
        assert item["description"]["identifier"]=="epicskills:ability_stone"
        atlas=json.loads(z.read(RP+"textures/item_texture.json"))
        icon=item["components"]["minecraft:icon"]["textures"]["default"]
        texture=atlas["texture_data"][icon]["textures"]
        assert z.read(RP+texture+".png")==source.read("assets/epicskills/textures/item/ability_stone.png")
        gui="assets/epicskills/textures/gui/"
        icons=[s for s in source.namelist() if s.startswith(gui) and s.endswith(".png")]
        assert len([p for p in icons if "/node/" in p])==20
        for path in icons:
            assert z.read(RP+"textures/epicskills/"+path.removeprefix(gui))==source.read(path)
        audio=json.loads(z.read(RP+"sounds/sound_definitions.json"))["sound_definitions"]
        for event in ("hover","gain_ability_points"):
            sample=audio["epicskills.ui."+event]["sounds"][0]
            assert z.read(RP+sample+".ogg")==source.read("assets/epicskills/sounds/ui/"+event+".ogg")
        skills=set()
        for page in ("battleborn","infernal_might"):
            for node in json.loads(source.read(f"data/epicskills/epicskills/entry/{page}.json"))["nodes"]:
                skills.add(node["skill"].removeprefix("epicfight:"))
        registry=set(re.findall(r"Entry\{Id::([a-z_]+)",(core/"src/skills.hpp").read_text(encoding="utf-8")))
        assert len(skills)==23 and skills<=registry
        print(f"Verified 3 matching mod and pack icons, {len(icons)} GUI assets, 2 UI sounds, {len(skills)} skill bindings, native ABI and linked packs")


if __name__=="__main__":
    args=argparse.ArgumentParser()
    args.add_argument("jar",type=Path)
    args.add_argument("core",type=Path)
    params=args.parse_args()
    audit(params.jar,params.core)
