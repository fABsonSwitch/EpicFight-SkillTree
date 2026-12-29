"""Create a Windows client archive with the two generated packs."""
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo
import argparse
import hashlib
import json
import tempfile
import tomllib
from build_packs import packs, BP, RP, VERSION
from import_reference import OUT

MOD = "fABsEpicFightSkillTree"
ROOT = OUT.parent.parent


def package(jar):
    packs(jar)
    native = ROOT / "bin" / MOD
    manifest = json.loads((native/"manifest.json").read_text())
    lip = tomllib.loads((ROOT/"lip.toml").read_text(encoding="utf-8"))
    if manifest.get("version") != lip["version"]:
        raise ValueError("Rebuild the native manifest for the version in lip.toml")
    folder = f"mods/{MOD}/"
    if lip["variants"][""][0]["assets"][0]["place"] != [{"src":folder, "dest":folder}]:
        raise ValueError("Launcher installation must retain the full mod folder")
    if (manifest["name"] != MOD or manifest["entry"] != MOD+".dll" or
            manifest["platform"] != "client" or manifest["dependencies"] != [{"name":"fABsEpicFight"}]):
        raise ValueError("Unexpected native manifest")
    if manifest["modmenu"].get("icon") != "icon.png":
        raise ValueError("Native icon path must match the package")
    (native/"icon.png").write_bytes((ROOT/"icon.png").read_bytes())
    sources = {
        "mods/"+MOD+"/LICENSE":ROOT/"LICENSE",
        "mods/"+MOD+"/NOTICE.txt":ROOT/"NOTICE.txt",
        "mods/"+MOD+"/icon.png":native/"icon.png",
        "mods/"+MOD+"/manifest.json":native/"manifest.json",
        "mods/"+MOD+"/"+MOD+".dll":native/(MOD+".dll"),
        "mods/"+MOD+"/Template-CC0.txt":ROOT/"Template-CC0.txt",
    }
    base = folder
    root = ROOT/"build/packs"
    for folder, uid, names in [
        ("behavior_packs", BP, ["items/ability_stone.json"]),
        ("resource_packs", RP, ["textures/items/epicskills/ability_stone.png", "textures/item_texture.json",
                                 "texts/en_US.lang", "texts/languages.json"])]:
        prefix = folder + "/EpicFightSkillTree/"
        data = json.loads((root/prefix/"manifest.json").read_text())
        if data["header"]["uuid"] != uid or data["header"]["version"] != VERSION:
            raise ValueError("Pack ID mismatch")
        if uid == BP and data["dependencies"] != [{"uuid": RP, "version":VERSION}]:
            raise ValueError("Pack dependency mismatch")
        for name in [*names,"manifest.json","pack_icon.png"]:
            sources[base+prefix+name]=root/prefix/name

    rp = root/"resource_packs/EpicFightSkillTree"
    gui="assets/epicskills/textures/gui/"
    with ZipFile(jar) as upstream:
        images=["textures/epicskills/"+n.removeprefix(gui) for n in upstream.namelist()
                if n.startswith(gui) and n.endswith(".png")]
    for rel in [*images,"sounds/sound_definitions.json","sounds/epicskills/hover.ogg",
                "sounds/epicskills/gain_ability_points.ogg"]:
        sources[base+(rp/rel).relative_to(root).as_posix()]=rp/rel
    output = ROOT/"build/EpicFightSkillTree-client-windows-x64.zip"
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        archive = Path(temp)/output.name
        with ZipFile(archive,"w",ZIP_DEFLATED) as z:
            # Generated pack files receive a fresh mtime on each import.
            for path,source in sorted(sources.items()):
                entry = ZipInfo(path, (1980, 1, 1, 0, 0, 0))
                entry.create_system = 0
                entry.external_attr = 0x20
                z.writestr(entry,source.read_bytes(),compress_type=ZIP_DEFLATED)
        with ZipFile(archive) as z:
            if z.testzip() or sorted(z.namelist()) != sorted(sources):
                raise ValueError("Archive verification failed")
            for path,source in sources.items():
                if z.read(path) != source.read_bytes():
                    raise ValueError("Changed archive member "+path)
        archive.replace(output)
    digest = hashlib.sha256(output.read_bytes()).hexdigest()
    output.with_suffix(".zip.sha256").write_text(f"{digest}  {output.name}\n",encoding="ascii",newline="\n")
    print(output, digest)


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("jar",type=Path)
    package(parser.parse_args().jar)
