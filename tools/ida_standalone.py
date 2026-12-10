"""Open the matching Rangers.exe in IDA 9.3+ with IDAPython, then use
File > Script file (Alt+F7) to run this file. Save the database when finished.

Requires only IDAPython and the matching game executable.
Includes the full source-declaration sync: types and field notes, function and
global names/types, source comments, and call-site types/stack cleanup.
Recovered Pascal bodies and local variable names are not imported.

The importer keeps the normal three-way sync baseline in the database. If IDA
types or manual edits conflict, choose "Use source" in the dialog to import all
source declarations, or cancel to keep the database as it is. To inspect or resolve them in
IDA's Python console after running this file:
    srhd_report                         # complete last report
    srhd_sync(apply=False)               # preview
    srhd_sync(take_headers=["name:401000"])  # choose source for specific keys
It does not save or close IDA automatically. Re-running is supported.
"""

import base64
import json
import sys
import types
import zlib
from collections import Counter

_PAYLOAD = "__SRHD_PAYLOAD__"


def _srhd_load():
    """Load the unmodified sync modules in an isolated in-memory package."""
    payload = json.loads(zlib.decompress(base64.b85decode(_PAYLOAD)))
    package_name = "_srhd_standalone_sync"
    package = types.ModuleType(package_name)
    package.__path__ = []
    sys.modules[package_name] = package
    for name in ("merge", "counted_stack", "ida_backend"):
        qualified = package_name + "." + name
        module = types.ModuleType(qualified)
        module.__package__ = package_name
        module.__file__ = "<standalone SRHD/" + name + ".py>"
        sys.modules[qualified] = module
        setattr(package, name, module)
        exec(compile(payload["modules"][name], module.__file__, "exec"), module.__dict__)  # noqa: S102 -- bundled project modules
    return payload["manifest"], package.ida_backend.synchronize


def srhd_sync(apply=True, take_headers=(), interactive=False):
    """Apply or preview the embedded snapshot in the currently open database."""
    global srhd_report
    srhd_report = None
    if sys.version_info < (3, 9):  # noqa: UP036 -- recipient's IDAPython may be older
        raise RuntimeError("This importer requires Python 3.9+ in IDA 9.3+")
    try:
        import ida_ida
        import ida_kernwin
        import ida_nalt
    except ImportError as exc:
        raise RuntimeError("Run this file inside IDA: File > Script file (Alt+F7)") from exc
    version = tuple(int(part) for part in ida_kernwin.get_kernel_version().split(".")[:2])
    if version < (9, 3):
        raise RuntimeError("This sync adapter requires IDA 9.3 or newer")
    manifest, synchronize = _srhd_load()
    target = manifest["target"]
    digest = ida_nalt.retrieve_input_file_sha256()
    if not digest or bytes(digest).hex().lower() != target["sha256"].lower():
        raise ValueError(
            f"Wrong input executable: this export is for Rangers.exe build {target['build']} "
            f"(SHA-256 {target['sha256']}). Nothing imported.")
    if (ida_ida.inf_get_procname() != "metapc" or not ida_ida.inf_is_32bit_exactly()
            or ida_nalt.get_imagebase() != manifest["image_base"]):
        raise ValueError("Open the Win32 x86 executable at its original image base 0x400000")
    print(f"SRHD {target['build']}: validating {len(manifest['functions']):,} routines, "
          f"{len(manifest['types']):,} types and {len(manifest['globals']):,} globals...")
    ida_kernwin.show_wait_box("HIDECANCEL\nSynchronizing Space Rangers HD declarations...")
    try:
        srhd_report = synchronize(manifest, apply=apply, take_headers=take_headers)
    finally:
        ida_kernwin.hide_wait_box()
    counts = Counter(entry["status"] for entry in srhd_report["entries"])
    print("SRHD sync: " + ", ".join(f"{n:,} {status}" for status, n in sorted(counts.items())))
    if counts["conflict"]:
        print("Nothing imported: resolve the following conflicts, then run srhd_sync again.")
        for entry in srhd_report["entries"]:
            if entry["status"] == "conflict":
                print("  " + entry["key"])
        print('Full details: srhd_report. Choose source: srhd_sync(take_headers=["KEY", ...]).')
        if apply and interactive:
            choice = ida_kernwin.ask_buttons(
                "Use source", "Cancel", "", ida_kernwin.ASKBTN_BTN2,
                f"Space Rangers HD: {counts['conflict']} conflicting annotations.\n\n"
                "IDA library types and existing edits can differ from the source.\n"
                "Use source replaces the listed conflicts with source declarations\n"
                "and applies the complete import. Cancel leaves annotations unchanged.\n\n"
                "The conflicting keys are listed in the Output window.")
            if choice == ida_kernwin.ASKBTN_BTN1:
                keys = set(take_headers) | {entry["key"] for entry in srhd_report["entries"]
                                            if entry["status"] == "conflict"}
                return srhd_sync(take_headers=keys)
    elif srhd_report["applied"]:
        print("Sync complete. Save the database in IDA (Ctrl+S).")
        ida_kernwin.refresh_idaview_anyway()
    else:
        print("Preview only. Run srhd_sync() to apply.")
    return srhd_report


if __name__ == "__main__":
    srhd_report = srhd_sync(interactive=True)
