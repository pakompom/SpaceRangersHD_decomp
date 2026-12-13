"""Export this checkout's complete IDA sync as one distributable Python file.

Run with Python 3.9+ and Rust installed. No Delphi setup, Wine, game binary,
IDA installation, or third-party Python packages are needed to export.
The recipient needs only IDA 9.3+ with IDAPython and the matching Rangers.exe.
"""

import argparse
import base64
import json
import os
import shutil
import subprocess
import textwrap
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SHARED = Path(os.environ.get("PASMATCH_HOME", ROOT / "pasmatch")).resolve()
ADAPTER = SHARED / "adapters/ida"


def render(manifest, revision):
    target = manifest["target"]
    if not target.get("build") or len(target.get("sha256", "")) != 64:
        raise ValueError("The manifest needs a build and target SHA-256")
    payload = {
        "manifest": manifest,
        "revision": revision,
        "modules": {name: (ADAPTER / (name + ".py")).read_text(encoding="utf-8")
                    for name in ("merge", "counted_stack", "ida_backend")},
    }
    encoded = base64.b85encode(zlib.compress(
        json.dumps(payload, ensure_ascii=True, separators=(",", ":")).encode(), 9
    )).decode("ascii")
    literals = "\n".join("    " + repr(line) for line in textwrap.wrap(
        encoded, 100, break_on_hyphens=False))
    banner = (
        "# Space Rangers HD decompilation: standalone IDA sync\n"
        f"# Build: {target['build']} | Source commit: {revision}\n"
        f"# Rangers.exe SHA-256: {target['sha256']}\n"
        "# Generated from the working tree; includes uncommitted source edits.\n"
    )
    for name in ("LICENSE", "NOTICE.md"):
        banner += "#\n# " + name + "\n"
        banner += "\n".join("# " + line for line in
                            (ROOT / name).read_text(encoding="utf-8").splitlines()) + "\n"
    banner += "\n"
    runtime = (ROOT / "tools/ida_standalone.py").read_text(encoding="utf-8")
    return banner + runtime.replace('"__SRHD_PAYLOAD__"', "(\n" + literals + "\n)")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-o", "--output", type=Path,
                        help="destination .py (default: exports/ida/srhd-BUILD.py)")
    args = parser.parse_args()
    if not shutil.which("cargo"):
        parser.error("Install Rust to export; recipients do not need it. Compiler setup is not needed.")
    # Cargo checks freshness and honors CARGO_TARGET_DIR. stdout is only the
    # manifest; build diagnostics remain visible on stderr.
    result = subprocess.run(
        ["cargo", "run", "--manifest-path", str(SHARED / "Cargo.toml"), "--locked",
         "--release", "--bin", "pasmatch", "--", "sync", "manifest"],
        cwd=ROOT, check=True, stdout=subprocess.PIPE, encoding="utf-8",
    )
    manifest = json.loads(result.stdout)
    # A fresh IDB can miss indirectly referenced routines. Supply only entry
    # boundaries from the checked-in inventory for this exact executable.
    inventory = json.loads((ROOT / "reference/native_ranges.json").read_text(encoding="utf-8"))
    if inventory["snapshot"]["sha256"] != manifest["target"]["sha256"]:
        raise ValueError("Native function inventory belongs to a different executable")
    entries = {}
    for item in manifest["functions"]:
        addr = item["addr"]
        for chunk in inventory["ranges"].get(str(addr), {}).get("chunks", []):
            if chunk["start"] == addr:
                entries[str(addr)] = chunk["end"]
    manifest["native_entries"] = entries
    revision = "unknown (source archive)"
    if shutil.which("git"):
        result = subprocess.run(["git", "rev-parse", "HEAD"], cwd=ROOT,
                                stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                                encoding="utf-8", check=False)
        if result.returncode == 0:
            revision = result.stdout.strip()
    output = args.output or ROOT / "exports/ida" / f"srhd-{manifest['target']['build']}.py"
    if output.suffix.lower() != ".py":
        parser.error("The output must have a .py extension for IDA's Script file command")
    script = render(manifest, revision)
    compile(script, str(output), "exec")
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(script, encoding="utf-8")
    print(f"Exported {output.resolve()} ({len(script.encode('utf-8')):,} bytes)")
    print(f"{len(manifest['functions']):,} routines, {len(manifest['types']):,} types, "
          f"{len(manifest['globals']):,} globals, including call-site annotations.")
    print("Send only this .py file. In IDA: File > Script file, then save the database.")


if __name__ == "__main__":
    main()
