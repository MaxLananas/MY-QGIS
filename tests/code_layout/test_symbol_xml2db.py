#!/usr/bin/env python3
"""Exercise style database conversion using only the Python standard library."""

import importlib.util
import sqlite3
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from xml.dom.minidom import parse, parseString
from xml.parsers.expat import ExpatError

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "symbol_xml2db.py"
spec = importlib.util.spec_from_file_location("symbol_xml2db", SCRIPT)
converter = importlib.util.module_from_spec(spec)
spec.loader.exec_module(converter)


class TestSymbolXml2Db(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.xml = Path(self.directory.name) / "style.xml"
        self.db = Path(self.directory.name) / "style.db"

    def convert(self, xml):
        self.xml.write_text(xml, encoding="utf-8")
        converter.convert_style(self.xml, self.db)

    def rows(self, query):
        with sqlite3.connect(self.db) as conn:
            return conn.execute(query).fetchall()

    def test_ramp_favorites_without_symbols(self):
        self.convert("""<qgis_style><symbols/><colorramps>
          <colorramp name="favorite" favorite="1"/>
          <colorramp name="default"/>
          <colorramp name="not-favorite" favorite="0"/>
        </colorramps></qgis_style>""")
        self.assertEqual(
            self.rows("SELECT name, favorite FROM colorramp ORDER BY name"),
            [("default", 0), ("favorite", 1), ("not-favorite", 0)],
        )

    def test_symbol_favorite_does_not_override_ramps(self):
        self.convert("""<qgis_style><symbols><symbol name="s" favorite="1"/></symbols>
          <colorramps><colorramp name="r" favorite="0"/></colorramps></qgis_style>""")
        self.assertEqual(self.rows("SELECT favorite FROM symbol"), [(1,)])
        self.assertEqual(self.rows("SELECT favorite FROM colorramp"), [(0,)])

    def test_native_nested_symbol_is_not_duplicated(self):
        self.convert("""<qgis_style><symbols><symbol name="parent"><layer>
          <symbol name="@parent@0"><layer/></symbol>
        </layer></symbol></symbols></qgis_style>""")
        rows = self.rows("SELECT name, xml FROM symbol")
        self.assertEqual(len(rows), 1)
        with parseString(rows[0][1]) as dom:
            self.assertEqual(len(dom.getElementsByTagName("symbol")), 2)

    def test_legacy_child_before_parent(self):
        self.convert("""<qgis_style><symbols>
          <symbol name="@parent@0"><layer/></symbol>
          <symbol name="parent"><layer/></symbol>
        </symbols></qgis_style>""")
        rows = self.rows("SELECT name, xml FROM symbol")
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0][0], "parent")
        with parseString(rows[0][1]) as dom:
            self.assertEqual(len(dom.getElementsByTagName("symbol")), 2)

    def test_unknown_legacy_parent_rolls_back_schema(self):
        self.xml.write_text(
            '<qgis_style><symbols><symbol name="@missing@0"/></symbols></qgis_style>'
        )
        with self.assertRaisesRegex(ValueError, "Unknown parent symbol"):
            converter.convert_style(self.xml, self.db)
        self.assertEqual(
            self.rows("SELECT name FROM sqlite_master WHERE type='table'"), []
        )

    def test_invalid_legacy_layer_rolls_back(self):
        for index in (-1, 1):
            with self.subTest(index=index):
                self.xml.write_text(f"""<qgis_style><symbols>
                  <symbol name="parent"><layer/></symbol>
                  <symbol name="@parent@{index}"/>
                </symbols></qgis_style>""")
                with self.assertRaisesRegex(ValueError, "Invalid layer index"):
                    converter.convert_style(self.xml, self.db)
                self.assertEqual(
                    self.rows("SELECT name FROM sqlite_master WHERE type='table'"), []
                )

    def test_failed_import_preserves_existing_database(self):
        self.convert(
            '<qgis_style><symbols><symbol name="existing"/></symbols></qgis_style>'
        )
        self.xml.write_text("""<qgis_style><symbols>
          <symbol name="new"/><symbol name="existing"/>
        </symbols></qgis_style>""")
        with self.assertRaises(sqlite3.IntegrityError):
            converter.convert_style(self.xml, self.db)
        self.assertEqual(self.rows("SELECT name FROM symbol"), [("existing",)])

    def test_bad_xml_does_not_create_database(self):
        self.xml.write_text("<not-closed>")
        with self.assertRaises(ExpatError):
            converter.convert_style(self.xml, self.db)
        self.assertFalse(self.db.exists())

    def test_unicode_and_quotes(self):
        self.convert("""<qgis_style><symbols><symbol name="Été d'hiver"/></symbols>
          <colorramps><colorramp name="Océan"/></colorramps></qgis_style>""")
        self.assertEqual(self.rows("SELECT name FROM symbol"), [("Été d'hiver",)])
        self.assertEqual(self.rows("SELECT name FROM colorramp"), [("Océan",)])

    def test_symbol_name_containing_at_sign(self):
        self.convert(
            '<qgis_style><symbols><symbol name="mail@example"/></symbols></qgis_style>'
        )
        self.assertEqual(self.rows("SELECT name FROM symbol"), [("mail@example",)])

    def test_nested_ramp_is_not_added_as_a_standalone_ramp(self):
        self.convert("""<qgis_style><symbols><symbol name="gradient"><layer>
          <colorramp name="[source]" favorite="1"/>
        </layer></symbol></symbols><colorramps><colorramp name="standalone"/></colorramps>
        </qgis_style>""")
        self.assertEqual(self.rows("SELECT name FROM colorramp"), [("standalone",)])
        with parseString(self.rows("SELECT xml FROM symbol")[0][0]) as dom:
            self.assertEqual(len(dom.getElementsByTagName("colorramp")), 1)

    def test_invalid_ramp_favorite_rolls_back_symbols(self):
        self.xml.write_text("""<qgis_style><symbols><symbol name="new"/></symbols>
          <colorramps><colorramp name="invalid" favorite="not-a-number"/></colorramps>
        </qgis_style>""")
        with self.assertRaises(ValueError):
            converter.convert_style(self.xml, self.db)
        self.assertEqual(
            self.rows("SELECT name FROM sqlite_master WHERE type='table'"), []
        )

    def test_repository_style_round_trip(self):
        source = ROOT / "resources" / "symbology-style.xml"
        converter.convert_style(source, self.db)
        with parse(str(source)) as dom:
            symbols = {
                node.getAttribute("name"): node.toxml()
                for node in dom.getElementsByTagName("symbol")
                if node.parentNode.tagName == "symbols"
            }
            ramps = {
                node.getAttribute("name"): int(node.getAttribute("favorite") or "0")
                for node in dom.getElementsByTagName("colorramp")
                if node.parentNode.tagName == "colorramps"
            }
        self.assertEqual(dict(self.rows("SELECT name, xml FROM symbol")), symbols)
        self.assertEqual(dict(self.rows("SELECT name, favorite FROM colorramp")), ramps)
        self.assertEqual(self.rows("PRAGMA integrity_check"), [("ok",)])

    def test_cli_from_another_working_directory(self):
        self.xml.write_text(
            '<qgis_style><symbols><symbol name="cli"/></symbols></qgis_style>'
        )
        subprocess.run(
            [sys.executable, str(SCRIPT), str(self.xml), str(self.db)],
            cwd=self.directory.name,
            check=True,
            capture_output=True,
        )
        self.assertEqual(self.rows("SELECT name FROM symbol"), [("cli",)])


if __name__ == "__main__":
    unittest.main()
