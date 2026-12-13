"""Standalone packaging and target guards, without an IDA installation."""

import contextlib
import importlib.util
import io
import sys
import types
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("export_ida", ROOT / "tools/export_ida.py")
EXPORTER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(EXPORTER)


class StandaloneExportTests(unittest.TestCase):
    def setUp(self):
        self.manifest = {
            "version": 1, "image_base": 0x400000,
            "target": {"build": "2025-10-13", "sha256": "ab" * 32},
            "functions": [], "types": [], "globals": [], "virtual_calls": [],
            "forwards": "",
        }
        script = EXPORTER.render(self.manifest, "test-revision")
        self.module = types.ModuleType("test_bundle")
        exec(compile(script, "<export>", "exec"), self.module.__dict__)  # noqa: S102 -- generated test artifact

    def test_bundle_loads_without_repository_on_import_path(self):
        # Exclude source checkouts while keeping standard-library imports available.
        search_path = [entry for entry in sys.path if not any(
            Path(entry).resolve().is_relative_to(root) for root in (ROOT, EXPORTER.SHARED))]
        with patch.dict(sys.modules), patch.object(sys, "path", search_path):
            sys.modules.pop("__future__", None)
            manifest, synchronize = self.module._srhd_load()
            self.assertEqual(manifest, self.manifest)
            self.assertEqual(synchronize.__module__, "_srhd_standalone_sync.ida_backend")
            self.assertEqual(sys.modules["_srhd_standalone_sync.merge"].decision(
                "manual", "source", {"actual": "previous"}), "conflict")
            self.assertIn("StackArg2", sys.modules["_srhd_standalone_sync.counted_stack"].specialize(
                "void __usercall f(...);", "int", 2))

    def run_import(self, *, digest="ab" * 32, base=0x400000, conflict=False, accept=False):
        complete = {"applied": True, "entries": []}
        synchronize = Mock(return_value=complete)
        if conflict:
            synchronize.side_effect = [
                {"applied": False, "entries": [{"key": "type:Existing", "status": "conflict"}]},
                complete,
            ]
        ui = Mock()
        ui.get_kernel_version.return_value = "9.3"
        ui.ASKBTN_BTN1, ui.ASKBTN_BTN2 = 1, 0
        ui.ask_buttons.return_value = 1 if accept else 0
        modules = {
            "ida_kernwin": ui,
            "ida_ida": types.SimpleNamespace(inf_get_procname=lambda: "metapc",
                                             inf_is_32bit_exactly=lambda: True),
            "ida_nalt": types.SimpleNamespace(retrieve_input_file_sha256=lambda: bytes.fromhex(digest),
                                              get_imagebase=lambda: base),
        }
        with (patch.dict(sys.modules, modules), contextlib.redirect_stdout(io.StringIO()),
              patch.object(self.module, "_srhd_load", return_value=(self.manifest, synchronize))):
            try:
                return self.module.srhd_sync(interactive=conflict), synchronize, ui
            finally:
                if digest != "ab" * 32 or base != 0x400000:
                    synchronize.assert_not_called()
                    ui.show_wait_box.assert_not_called()

    def test_wrong_executable_is_rejected_before_sync(self):
        with self.assertRaisesRegex(ValueError, "Wrong input executable"):
            self.run_import(digest="cd" * 32)

    def test_rebased_database_is_rejected_before_sync(self):
        with self.assertRaisesRegex(ValueError, "original image base"):
            self.run_import(base=0x500000)

    def test_matching_target_runs_complete_manifest(self):
        report, synchronize, ui = self.run_import()
        synchronize.assert_called_once_with(self.manifest, apply=True, take_headers=())
        ui.hide_wait_box.assert_called_once()
        self.assertTrue(report["applied"])
        self.assertIs(report, self.module.srhd_report)

    def test_conflict_dialog_cancel_keeps_preflight_report(self):
        report, synchronize, ui = self.run_import(conflict=True)
        self.assertFalse(report["applied"])
        self.assertEqual(synchronize.call_count, 1)
        ui.ask_buttons.assert_called_once()

    def test_conflict_dialog_uses_only_reported_keys(self):
        report, synchronize, ui = self.run_import(conflict=True, accept=True)
        self.assertTrue(report["applied"])
        self.assertEqual(synchronize.call_count, 2)
        self.assertEqual(synchronize.call_args.kwargs["take_headers"], {"type:Existing"})
        ui.ask_buttons.assert_called_once()

    def test_inventory_entry_protects_existing_chunks_and_data(self):
        funcs, memory = Mock(), Mock()
        funcs.get_fchunk.return_value = None
        memory.get_item_head.side_effect = lambda ea: ea
        memory.is_code.return_value = True
        memory.get_item_size.return_value = 1
        segment = types.SimpleNamespace(end_ea=0x2000, perm=1)
        modules = {"ida_funcs": funcs, "ida_bytes": memory,
                   "ida_xref": Mock(), "idautils": Mock(),
                   "ida_segment": types.SimpleNamespace(getseg=lambda ea: segment, SEGPERM_EXEC=1)}
        with patch.dict(sys.modules, modules):
            self.module._srhd_load()
            can_create = sys.modules["_srhd_standalone_sync.ida_backend"].can_create_function_entry
            self.assertTrue(can_create(0x1000, 0x1004))
            funcs.get_fchunk.side_effect = lambda ea: object() if ea == 0x1002 else None
            self.assertFalse(can_create(0x1000, 0x1004))
            funcs.get_fchunk.side_effect = None
            memory.is_code.return_value = False
            self.assertFalse(can_create(0x1000, 0x1004))

    def test_inferred_padding_protects_references_and_definite_types(self):
        memory, nalt, utils = Mock(), Mock(), Mock()
        memory.get_item_head.side_effect = lambda ea: ea if ea == 0x1000 else 0x1000
        memory.get_item_size.return_value = 4
        memory.get_data_elsize.return_value = 4
        memory.is_data.return_value = True
        memory.is_strlit.return_value = False
        memory.has_user_name.return_value = False
        memory.get_cmt.return_value = None
        nalt.is_userti.return_value = False
        nalt.get_tinfo.return_value = False
        utils.XrefsTo.return_value = []
        modules = {"ida_bytes": memory, "ida_nalt": nalt,
                   "ida_typeinf": Mock(), "idautils": utils}
        item = {"addr": 0x1000, "size": 1}
        with patch.dict(sys.modules, modules):
            self.module._srhd_load()
            can_shrink = sys.modules["_srhd_standalone_sync.ida_backend"].can_shrink_inferred_scalar
            self.assertTrue(can_shrink(item, {}, {0x1000: item}))
            self.assertFalse(can_shrink(item, {"prototype:1000": {}}, {0x1000: item}))
            utils.XrefsTo.side_effect = lambda ea, flags: [object()] if ea == 0x1002 else []
            self.assertFalse(can_shrink(item, {}, {0x1000: item}))
            utils.XrefsTo.side_effect = None
            nalt.is_userti.return_value = True
            self.assertFalse(can_shrink(item, {}, {0x1000: item}))

    def test_inventory_body_can_split_inferred_data_but_protects_chunks(self):
        funcs, memory, nalt, ua = Mock(), Mock(), Mock(), Mock()
        funcs.get_fchunk.return_value = None
        memory.is_code.return_value = False
        memory.get_item_head.return_value = 0xFFF
        memory.get_item_size.return_value = 16
        memory.has_user_name.return_value = False
        memory.get_cmt.return_value = None
        nalt.is_userti.return_value = False
        ua.decode_insn.return_value = 1
        ua.insn_t.return_value.get_canon_mnem.return_value = 'retn'
        modules = {"ida_funcs": funcs, "ida_bytes": memory, "ida_nalt": nalt,
                   "ida_ua": ua, "ida_segment": types.SimpleNamespace(
                       getseg=lambda ea: types.SimpleNamespace(end_ea=0x2000))}
        item = {"addr": 0x1000, "codeend": 0x1004}
        with patch.dict(sys.modules, modules):
            self.module._srhd_load()
            instructions = sys.modules["_srhd_standalone_sync.ida_backend"].declared_code_instructions
            self.assertEqual(instructions(item, {0x1000}, inventory=True),
                             [(ea, 1) for ea in range(0x1000, 0x1004)])
            with self.assertRaisesRegex(ValueError, 'annotated data'):
                instructions(item, {0x1000})
            nalt.is_userti.return_value = True
            with self.assertRaisesRegex(ValueError, 'annotated data'):
                instructions(item, {0x1000}, inventory=True)
            nalt.is_userti.return_value = False
            funcs.get_fchunk.side_effect = lambda ea: object() if ea == 0x1002 else None
            with self.assertRaisesRegex(ValueError, 'existing chunk'):
                instructions(item, {0x1000}, inventory=True)


if __name__ == "__main__":
    unittest.main()
