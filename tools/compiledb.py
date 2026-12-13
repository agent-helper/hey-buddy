"""Export only the active C++ compiler's system headers for clangd."""
import subprocess
from pathlib import Path
from typing import TYPE_CHECKING, Protocol, Callable, cast

if TYPE_CHECKING:
    # SCons injects these names when PlatformIO loads this script.
    # These declarations are for the editor only, not runtime replacements.
    class Platform(Protocol):
        def get_package_dir(self, name: str) -> str: ...

    class BuildEnvironment(Protocol):
        def PioPlatform(self) -> Platform: ...
        def __getitem__(self, key: str) -> dict[str, str]: ...
        def AppendUnique(self, *, CPPPATH: list[str]) -> None: ...

    Import = cast(Callable[[str], None], globals()["Import"])
    env = cast(BuildEnvironment, globals()["env"])
    COMMAND_LINE_TARGETS = cast(list[str], globals()["COMMAND_LINE_TARGETS"])

Import("env")

if "compiledb" in COMMAND_LINE_TARGETS:
    compiler = str(Path(env.PioPlatform().get_package_dir("toolchain-xtensa-esp32s3"))
                   / "bin" / "xtensa-esp32s3-elf-g++")
    result = subprocess.run(
        [compiler, "-E", "-x", "c++", "-", "-v"],
        input="", text=True, capture_output=True, check=True,
        env=env["ENV"],
    )
    includes: list[str] = []
    collecting = False
    for line in result.stderr.splitlines():
        if "#include <...> search starts here:" in line:
            collecting = True
        elif "End of search list." in line:
            collecting = False
        elif collecting:
            includes.append(line.strip())
    if not includes:
        raise RuntimeError("Could not discover C++ toolchain headers")
    env.AppendUnique(CPPPATH=includes)
