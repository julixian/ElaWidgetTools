"""Configure, build and install ElaWidgetTools with the local Qt SDK."""

import argparse
import shutil
import subprocess
import tomllib
from pathlib import Path


kScriptRoot = Path(__file__).resolve().parent
kBuildDir = kScriptRoot / "out" / "build"
kInstallDir = kScriptRoot / "Install"


def qtRoot() -> Path:
    with (kScriptRoot / "build-local.toml").open("rb") as config:
        qt = Path(tomllib.load(config)["windows"]["qt_root"])
    if not any((qt / "lib" / "cmake" / version).is_dir()
               for version in ("Qt6", "Qt5")):
        raise RuntimeError(f"Qt SDK is missing or incomplete: {qt}")
    return qt


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--no-example", dest="noExample", action="store_true", help="skip ElaWidgetToolsExample"
    )
    args = parser.parse_args()

    if shutil.which("cmake") is None:
        raise RuntimeError("cmake was not found in PATH")
    qt = qtRoot()
    subprocess.run(
        [
            "cmake", "-S", str(kScriptRoot), "-B", str(kBuildDir),
            f"-DQT_SDK_DIR={qt}",
            f"-DCMAKE_INSTALL_PREFIX={kInstallDir}",
            f"-DELAWIDGETTOOLS_BUILD_EXAMPLE={'OFF' if args.noExample else 'ON'}",
        ],
        check=True,
    )
    subprocess.run(
        ["cmake", "--build", str(kBuildDir), "--config", "Release",
         "--target", "install", "--parallel"],
        check=True,
    )


if __name__ == "__main__":
    main()
