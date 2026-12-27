# Pulsar Build Script, by Erythtini
# Adapted to Vanza Kart: only what changed is compiled, several files at a time

import os
import re
import sys
import subprocess
import glob
import concurrent.futures
import datetime
import shutil

### Config
# COMPILER may need to be adjusted depending on your CW path
# RIIVO is where Dolphin's packs are; {pack} is VKBeta or VanzaKart

ENGINE = "KamekInclude"
GAMESOURCE = "GameSource"
PULSAR = "PulsarEngine"
BUILD = "build"

RIIVO = os.path.expanduser("~/Desktop/Giochs/Dolphin-x64/User/Load/Riivolution/{pack}/{pack}/Binaries")

COMPILER = "C:/Program Files (x86)/Freescale/CW for MPC55xx and MPC56xx 2.10/PowerPC_EABI_Tools/Command_Line_Tools/mwcceppc.exe"
FLAGS = ["-I-", "-i", ENGINE, "-i", GAMESOURCE, "-i", PULSAR, "-opt", "all", "-inline", "auto", "-enum", "int", "-fp", "hard",
         "-sdata", "0", "-sdata2", "0", "-maxerrors", "1", "-func_align", "4", "-MD", "-gccdep"]
LINKER = "KamekLinker/OfflineBuild/Kamek.exe"

# These change the code, so each combination keeps its own .o files (build/obj/...) and none can end up in another's Code.pul
DEFINES = {
    "-beta": "BETA",        # regions +100 and the beta's rating bonus; copied into the VKBeta pack
    "-prod": "PROD",        # a release: online logins are refused with the Gecko handler loaded
    "-diag": "ACDIAG",      # AntiCheatDiag.cpp logs instead of halting: never ship it
    "-vkdiag": "VKDIAG",    # console boot diagnostics (Debug/Diag.cpp): goes to build/diag, never into a pack
    "-p24test": "P24TEST",  # 6 CPUs per console online: never publish it
}
OPTIONS = {
    "-stablepack": "also copy a build without -beta into the VanzaKart pack",
    "-nocopy": "build only, the packs keep their Code.pul",
    "-full": "compile everything again",
}

def log(text: str) -> None:
    print(f"{datetime.datetime.now():%H:%M:%S} {text}", flush=True)

def finish(code: int) -> None:
    try: input("Press enter to close.")
    except EOFError: pass  # run by another script, there is no window to keep open
    sys.exit(code)

def obj_path(cpp: str) -> str:
    return os.path.join(OBJ, os.path.splitext(os.path.basename(cpp))[0] + ".o")

def get_deps(obj: str) -> list[str] | None:
    d_path = os.path.splitext(obj)[0] + ".d"
    if not os.path.exists(d_path): return None
    with open(d_path, "r") as f:
        paths = re.split(r"(?<!\\)\s+", f.read().replace("\\\n", "\n").strip())  # a space inside a path has a \ before it
    return [p.replace("\\ ", " ") for p in paths[1:]]  # 0 is .o name, then the .cpp and its headers

def should_rebuild(cpp: str) -> bool:
    obj = obj_path(cpp)
    if not os.path.exists(obj): return True
    deps = get_deps(obj)
    if deps is None: return True
    obj_time = os.path.getmtime(obj)
    # this script too: its flags may have changed. A header that is gone counts as changed
    return any(not os.path.exists(d) or os.path.getmtime(d) > obj_time for d in deps + [os.path.basename(__file__)])

def compile_cpp(cpp: str) -> tuple[str, int, str]:
    obj = obj_path(cpp)
    proc = subprocess.run([COMPILER] + FLAGS + ["-c", "-o", obj, cpp], capture_output=True, text=True)

    # a failed compile must not leave yesterday's .o behind: the linker would happily use it
    if proc.returncode != 0 and os.path.exists(obj): os.remove(obj)
    return (cpp, proc.returncode, proc.stdout + proc.stderr)

if __name__ == "__main__":
    os.chdir(os.path.dirname(os.path.abspath(__file__)))

    args = [a.lower() for a in sys.argv[1:]]
    unknown = [a for a in args if a not in DEFINES and a not in OPTIONS]
    if unknown:
        print("Unknown option(s):", " ".join(unknown))
        print("Options:", " ".join([*DEFINES, *OPTIONS]))
        sys.exit(1)

    defines = [d for a, d in DEFINES.items() if a in args]
    FLAGS += [f"-D{d}" for d in defines]
    pack = "VKBeta" if "BETA" in defines else "VanzaKart"
    OBJ = os.path.join(BUILD, "obj", "-".join(defines).lower() or "stable")
    os.makedirs(OBJ, exist_ok=True)
    log(f"Building {' '.join(defines) or 'stable (dev: no -prod)'}")

    # kamek.cpp and RuntimeWrite.cpp come first in the link
    cpp_files = [f"{ENGINE}/kamek.cpp", f"{ENGINE}/RuntimeWrite.cpp"]
    cpp_files += [os.path.join(d, f) for d, _, files in os.walk(PULSAR) for f in files if f.endswith(".cpp")]
    names = [obj_path(f).lower() for f in cpp_files]
    double = [f for f, n in zip(cpp_files, names) if names.count(n) > 1]
    if double:
        log(f"BUILD FAILED: two files of the same name would share one .o: {', '.join(double)}")
        finish(1)

    # build cpp files (in parallel!)
    modified = cpp_files if "-full" in args else [f for f in cpp_files if should_rebuild(f)]
    log(f"Compiling {len(modified)} of {len(cpp_files)} files...")
    # 4 at a time: each compiler first waits for its license, and with 16 a full build took 180 s instead of 136
    with concurrent.futures.ThreadPoolExecutor(4) as executor:
        failed = [r for r in executor.map(compile_cpp, modified) if r[1] != 0]

    # never link after a failed compile: the output would be stale code with a fresh timestamp
    if failed:
        for _, _, output in failed: print(output)
        log(f"BUILD FAILED: {len(failed)} file(s) did not compile. Nothing was linked or copied.")
        for cpp, _, _ in failed: print(f"    {cpp}")
        finish(1)

    # link objects into binary: only those of today's .cpp files, a deleted one's .o stays out
    log("Linking...")
    out = os.path.join(BUILD, "diag") if "VKDIAG" in defines else BUILD
    os.makedirs(out, exist_ok=True)
    code_pul = os.path.join(out, "Code.pul")
    proc = subprocess.run([os.path.abspath(LINKER)] + [obj_path(f) for f in cpp_files] + ["-dynamic", f"-externals={GAMESOURCE}/symbols.txt",
        f"-versions={GAMESOURCE}/versions.txt", f"-output-combined={code_pul}", f"-output-map={out}/Code.$KV$.map"],
        capture_output=True, text=True)
    if proc.returncode != 0:
        print(proc.stdout + proc.stderr)
        log("LINK FAILED. Nothing was copied.")
        finish(1)
    log(f"{code_pul}: {os.path.getsize(code_pul)} bytes")

    # copy binary to the pack. A stable build has to ask for it, so that a test can't overwrite the stable pack by mistake
    if "VKDIAG" in defines or "-nocopy" in args or ("BETA" not in defines and "-stablepack" not in args):
        log("Not copied into a pack")
    else:
        dest = RIIVO.format(pack=pack)
        if not os.path.isdir(dest):
            log(f"NOT COPIED: {dest} doesn't exist")
            finish(1)
        shutil.copy(code_pul, dest)
        log(f"Copied to {dest}")
    finish(0)
