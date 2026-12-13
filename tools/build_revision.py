"""Record the local build date in the active environment's build directory."""
from datetime import date
from pathlib import Path

Import("env")

build_date = date.today().strftime("%Y%m%d")

directory = Path(env.subst("$BUILD_DIR")) / "generated"
directory.mkdir(parents=True, exist_ok=True)
header = directory / "buddy_build_revision.h"
version = env.GetProjectOption("custom_firmware_version")
content = f'#pragma once\n#define BUDDY_BUILD_LABEL "Build {version} {build_date}"\n'
if not header.exists() or header.read_text() != content:
    header.write_text(content)
env.AppendUnique(CPPPATH=[str(directory)])
