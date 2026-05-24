import os
import shutil
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parent
BUILD = ROOT / "build"
RESULTS = ROOT / "results"
PLOTS = ROOT / "plots"


def find_cmake():
    found = shutil.which("cmake")
    if found:
        return found

    candidates = [
        Path(r"C:\Program Files\CMake\bin\cmake.exe"),
        Path(r"C:\Program Files (x86)\CMake\bin\cmake.exe"),
    ]
    for candidate in candidates:
        if candidate.exists():
            return str(candidate)
    return None


def find_visual_studio_build_tools():
    candidates = [
        Path(r"C:\Program Files\Microsoft Visual Studio\2022\BuildTools"),
        Path(r"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools"),
        Path(r"C:\Program Files\Microsoft Visual Studio\2022\Community"),
        Path(r"C:\Program Files\Microsoft Visual Studio\2022\Professional"),
        Path(r"C:\Program Files\Microsoft Visual Studio\2022\Enterprise"),
    ]
    for candidate in candidates:
        if (candidate / "VC" / "Auxiliary" / "Build" / "vcvars64.bat").exists():
            return candidate
    return None


def run(command, cwd=ROOT):
    print("+", " ".join(str(part) for part in command))
    subprocess.run(command, cwd=cwd, check=True)


def detect_generator():
    if find_cmake() is None:
        raise RuntimeError(
            "cmake was not found on PATH.\n\n"
            "Install a Windows C++ toolchain first, then reopen PowerShell.\n"
            "Recommended winget commands:\n"
            "  winget install --id Kitware.CMake -e\n"
            "  winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override "
            "\"--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended\"\n\n"
            "Alternative MinGW route:\n"
            "  winget install --id MSYS2.MSYS2 -e\n"
            "Then install mingw-w64 GCC from the MSYS2 shell and add its bin directory to PATH."
        )

    if shutil.which("g++") or shutil.which("gcc"):
        mingw32_make = shutil.which("mingw32-make")
        make = shutil.which("make")
        if mingw32_make:
            return ["-G", "MinGW Makefiles"], ["--", "-j"]
        if make:
            return ["-G", "Unix Makefiles"], ["--", "-j"]

    if shutil.which("ninja"):
        return ["-G", "Ninja"], []

    if shutil.which("cl") or find_visual_studio_build_tools():
        return [], ["--config", "Release"]

    raise RuntimeError(
        "No C++ compiler was found on PATH.\n\n"
        "Open 'x64 Native Tools Command Prompt for VS 2022' if MSVC is installed, "
        "or install Visual Studio Build Tools / MinGW-w64 and reopen PowerShell."
    )


def find_binary():
    candidates = [
        BUILD / "dts_benchmark.exe",
        BUILD / "dts_benchmark",
        BUILD / "Release" / "dts_benchmark.exe",
        BUILD / "Release" / "dts_benchmark",
        BUILD / "Debug" / "dts_benchmark.exe",
        BUILD / "Debug" / "dts_benchmark",
    ]
    for candidate in candidates:
        if candidate.exists():
            return candidate
    raise FileNotFoundError("Could not find dts_benchmark executable under build/")


def main():
    BUILD.mkdir(exist_ok=True)
    RESULTS.mkdir(exist_ok=True)
    PLOTS.mkdir(exist_ok=True)

    generator_args, build_extra_args = detect_generator()
    cmake = find_cmake()
    configure = [cmake, "-S", str(ROOT), "-B", str(BUILD)] + generator_args
    if not any(arg in ("--config", "Release") for arg in build_extra_args):
        configure.append("-DCMAKE_BUILD_TYPE=Release")

    run(configure)
    run([cmake, "--build", str(BUILD)] + build_extra_args)

    binary = find_binary()
    print(f"Running benchmark binary: {binary}")
    run([str(binary)])

    benchmark_csv = RESULTS / "benchmark_results.csv"
    ablation_csv = RESULTS / "ablation_results.csv"
    if not benchmark_csv.exists() or not ablation_csv.exists():
        raise FileNotFoundError("Expected benchmark CSV files were not created")

    print(f"Created {benchmark_csv}")
    print(f"Created {ablation_csv}")

    run([sys.executable, str(ROOT / "plot_results.py")])
    run([sys.executable, str(ROOT / "generate_report.py")])
    print("Experiment pipeline complete.")


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print(f"\nERROR: {exc}", file=sys.stderr)
        sys.exit(1)
