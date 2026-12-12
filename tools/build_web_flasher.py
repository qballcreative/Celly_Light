#!/usr/bin/env python3
"""Celly Light - QBall Creative - MIT licence

Builds the firmware for the web flasher (ESP Web Tools) and copies it into docs/firmware/.

Run it from the PlatformIO terminal in VS Code (Terminal > New Terminal), in the firmware folder:
    python tools/build_web_flasher.py

It builds both boards, joins each build's 4 pieces into one file that goes at address 0,
and writes docs/manifest-8mb.json and docs/manifest-4mb.json with the current version.
Then commit and push; GitHub Pages serves the docs/ folder.
"""
import json, os, re, shutil, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DOCS = ROOT / "docs"
OUT = DOCS / "firmware"
BOARDS = {"8mb": ("esp32s3_8mb", "8MB"), "4mb": ("esp32s3_4mb", "4MB")}

def version():
    m = re.search(r'#define\s+CELLY_VERSION\s+"([^"]+)"', (ROOT / "src" / "Config.h").read_text())
    return m.group(1)

def pio():
    for c in ("pio", "platformio", str(Path.home() / ".platformio" / "penv" / "bin" / "pio"),
              str(Path.home() / ".platformio" / "penv" / "Scripts" / "pio.exe")):
        if shutil.which(c) or Path(c).exists():
            return c
    sys.exit("Can't find PlatformIO. Run this from the PlatformIO terminal in VS Code.")

def esptool_cmd():
    home = Path.home() / ".platformio"
    pk = home / "packages"
    # Older PlatformIO: tool-esptoolpy. Newer (esptool 5): tool-esptool.
    for d in sorted(pk.glob("tool-esptool*")):
        for p in (d / "esptool.py", d / "esptool" / "__main__.py"):
            if p.exists():
                return [sys.executable, str(p)] if p.name == "esptool.py" else [sys.executable, "-m", "esptool"], d
        for name in ("esptool", "esptool.exe"):
            if (d / name).is_file() and os.access(d / name, os.X_OK):
                return [str(d / name)], None
    # esptool installed as a Python module (PlatformIO's own Python first)
    for py in (home / "penv" / "bin" / "python", home / "penv" / "Scripts" / "python.exe", Path(sys.executable)):
        if py.exists() and subprocess.run([str(py), "-c", "import esptool"], capture_output=True).returncode == 0:
            return [str(py), "-m", "esptool"], None
    if shutil.which("esptool"):
        return ["esptool"], None
    sys.exit("Can't find esptool. Build once in PlatformIO (it downloads esptool), then run this again.")

def merge(out, size, b):
    cmd, path = esptool_cmd()
    env = dict(os.environ)
    if path is not None:
        env["PYTHONPATH"] = str(path) + os.pathsep + env.get("PYTHONPATH", "")
    parts = ["0x0", str(b / "bootloader.bin"), "0x8000", str(b / "partitions.bin"),
             "0xe000", str(boot_app0()), "0x10000", str(b / "firmware.bin")]
    # esptool 5 uses hyphens; older versions use underscores. Try the new form, then the old.
    new = cmd + ["--chip", "esp32s3", "merge-bin", "-o", str(out), "--flash-mode", "dio",
                 "--flash-freq", "80m", "--flash-size", size] + parts
    old = cmd + ["--chip", "esp32s3", "merge_bin", "-o", str(out), "--flash_mode", "dio",
                 "--flash_freq", "80m", "--flash_size", size] + parts
    if subprocess.run(new, env=env).returncode != 0:
        subprocess.run(old, env=env, check=True)

def boot_app0():
    for p in sorted((Path.home() / ".platformio" / "packages").glob("framework-arduinoespressif32*/**/boot_app0.bin")):
        return p
    sys.exit("Can't find boot_app0.bin (Arduino framework). Build once in PlatformIO first.")

def main():
    ver = version()
    OUT.mkdir(parents=True, exist_ok=True)
    pio_cmd = pio()
    for key, (env, size) in BOARDS.items():
        print(f"\n== Building {env} (Celly Light {ver}) ==")
        subprocess.run([pio_cmd, "run", "-e", env], cwd=ROOT, check=True)
        b = ROOT / ".pio" / "build" / env
        out = OUT / f"celly-light-{key}.bin"
        merge(out, size, b)
        # app-only image for the control page's "Upload firmware" (over WiFi)
        ota = OUT / f"celly-light-{key}-update.bin"
        shutil.copyfile(b / "firmware.bin", ota)
        manifest = {
            "name": "Celly Light",
            "version": ver,
            "home_assistant_domain": None,
            "new_install_prompt_erase": True,
            "builds": [{"chipFamily": "ESP32-S3", "parts": [{"path": f"firmware/{out.name}", "offset": 0}]}],
        }
        manifest.pop("home_assistant_domain")
        (DOCS / f"manifest-{key}.json").write_text(json.dumps(manifest, indent=2) + "\n")
        print(f"   wrote {out.relative_to(ROOT)} ({out.stat().st_size // 1024} KB) and docs/manifest-{key}.json")
        print(f"   wrote {ota.relative_to(ROOT)}: use this one for Upload firmware on the control page")
    print(f"\nDone. Commit and push the docs/ folder; the flasher will offer version {ver}.")

if __name__ == "__main__":
    main()
