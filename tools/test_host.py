"""Build and run the standalone firmware tests with a host C++ compiler."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main() -> None:
    tests = Path(__file__).resolve().parents[1] / "tests"
    sources = sorted(tests.glob("test_*.cpp"))
    if not sources:
        raise SystemExit(f"No tests found in {tests}")
    with TemporaryDirectory() as build:
        for source in sources:
            binary = Path(build) / source.stem
            subprocess.run(
                [os.environ.get("CXX", "c++"), "-std=c++17", str(source), "-o", str(binary)],
                check=True,
            )
            subprocess.run([str(binary)], check=True)
            print(f"PASS {source.name}", flush=True)
    print(f"{len(sources)} tests passed")


if __name__ == "__main__":
    main()
