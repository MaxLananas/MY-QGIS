#!/usr/bin/env python3
"""
/***************************************************************************
                               symbol_xml2db.py
                              -------------------
    begin                : 26-5-2012
    copyright            : (C) 2012 by Arunmozhi
    email                : aruntheguy at gmail dot com
 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

    The script creates a sqlite3 Db for storing the symbols which will be
    shipped with QGIS by default. It then converts symbols and colorramps
    in the symbology_ng_style.xml to the database table entries.
"""

import argparse
import sqlite3
from contextlib import closing
from pathlib import Path
from xml.dom.minidom import parse, parseString

RESOURCES = Path(__file__).resolve().parents[1] / "resources"

_symbol = (
    "CREATE TABLE IF NOT EXISTS symbol("
    "id INTEGER PRIMARY KEY,"
    "name TEXT UNIQUE,"
    "xml TEXT,"
    "favorite INTEGER)"
)

_colorramp = (
    "CREATE TABLE IF NOT EXISTS colorramp("
    "id INTEGER PRIMARY KEY,"
    "name TEXT UNIQUE,"
    "xml TEXT,"
    "favorite INTEGER)"
)

_tag = "CREATE TABLE IF NOT EXISTS tag(id INTEGER PRIMARY KEY,name TEXT)"
_tagmap = "CREATE TABLE IF NOT EXISTS tagmap(tag_id INTEGER NOT NULL,symbol_id INTEGER)"
_ctagmap = (
    "CREATE TABLE IF NOT EXISTS ctagmap(tag_id INTEGER NOT NULL,colorramp_id INTEGER)"
)
_smartgroup = (
    "CREATE TABLE IF NOT EXISTS smartgroup(id INTEGER PRIMARY KEY,name TEXT,xml TEXT)"
)
create_tables = [_symbol, _colorramp, _tag, _tagmap, _ctagmap, _smartgroup]


def convert_style(xmlfile, dbfile):
    """Import a style atomically, preserving nested symbols and ramp favorites."""
    # Parse before opening the output, so malformed input cannot create a database.
    with parse(str(xmlfile)) as dom, closing(sqlite3.connect(dbfile)) as conn:
        with conn:
            # sqlite3 does not start transactions for DDL automatically.
            conn.execute("BEGIN")
            for statement in create_tables:
                conn.execute(statement)

            legacy_symbols = []
            for symbol in dom.getElementsByTagName("symbol"):
                # Nested symbols are already serialized inside their parent. Only
                # old, flattened @parent@layer entries need attaching separately.
                if symbol.parentNode.tagName != "symbols":
                    continue
                name = symbol.getAttribute("name")
                if name.startswith("@"):
                    legacy_symbols.append(symbol)
                    continue
                conn.execute(
                    "INSERT INTO symbol (name, xml, favorite) VALUES (?, ?, ?)",
                    (name, symbol.toxml(), int(symbol.getAttribute("favorite") or "0")),
                )

            for symbol in legacy_symbols:
                name = symbol.getAttribute("name")
                parent_name, layer_number = name[1:].rsplit("@", 1)
                row = conn.execute(
                    "SELECT xml FROM symbol WHERE name=?", (parent_name,)
                ).fetchone()
                if row is None:
                    raise ValueError(f"Unknown parent symbol for {name!r}")
                with parseString(row[0]) as parent_dom:
                    parent = parent_dom.documentElement
                    layers = [
                        node
                        for node in parent.childNodes
                        if getattr(node, "tagName", None) == "layer"
                    ]
                    index = int(layer_number)
                    if index < 0 or index >= len(layers):
                        raise ValueError(f"Invalid layer index for {name!r}")
                    layers[index].appendChild(parent_dom.importNode(symbol, deep=True))
                    conn.execute(
                        "UPDATE symbol SET xml=? WHERE name=?",
                        (parent.toxml(), parent_name),
                    )

            for ramp in dom.getElementsByTagName("colorramp"):
                if ramp.parentNode.tagName != "colorramps":
                    continue
                conn.execute(
                    "INSERT INTO colorramp (name, xml, favorite) VALUES (?, ?, ?)",
                    (
                        ramp.getAttribute("name"),
                        ramp.toxml(),
                        int(ramp.getAttribute("favorite") or "0"),
                    ),
                )


def main():
    parser = argparse.ArgumentParser(
        description="Convert a QGIS style XML to a SQLite style database."
    )
    parser.add_argument(
        "xmlfile", nargs="?", type=Path, default=RESOURCES / "symbology-style.xml"
    )
    parser.add_argument(
        "dbfile", nargs="?", type=Path, default=RESOURCES / "symbology-style.db"
    )
    args = parser.parse_args()
    convert_style(args.xmlfile, args.dbfile)


if __name__ == "__main__":
    main()
