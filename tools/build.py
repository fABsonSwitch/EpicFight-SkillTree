"""Compile, test and package the Windows client from a Visual Studio developer shell."""
import argparse
from pathlib import Path
from subprocess import run
from sys import executable

from import_reference import generate, OUT

ROOT = OUT.parent.parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("jar", type=Path, help="Epic Fight: Skill Tree 21.3.3 JAR")
    parser.add_argument("--core", type=Path, default=ROOT.parent/"EpicFight",
                        help="Matching Epic Fight source checkout")
    parser.add_argument("--xmake", default="xmake", help="Path to xmake.exe")
    parser.add_argument("--test-only", action="store_true", help="Only run the portable logic tests")
    args = parser.parse_args()
    jar = args.jar.resolve(strict=True)
    core = args.core.resolve()

    def execute(*cmd):
        run(cmd, cwd=ROOT, check=True)

    generate(jar)
    execute("cl.exe", "/std:c++20", "/EHsc", "/nologo", "/I", "src", "/I", "build/generated",
            "tests/progress.cpp", "/Fo:build/progress.obj", "/Fe:build/progress.exe")
    execute(ROOT/"build/progress.exe")
    if args.test_only:
        return
    if not (core/"src/EpicFightApi.h").is_file():
        parser.error("Pass --core with a matching fABs Epic Fight source checkout")
    execute(args.xmake, "f", "-y", "-m", "release", "--target_type=client")
    execute(args.xmake, "-y")
    execute(executable, "tools/package_client.py", jar)
    execute(executable, "tests/reference.py", jar, core)


if __name__ == "__main__":
    main()
