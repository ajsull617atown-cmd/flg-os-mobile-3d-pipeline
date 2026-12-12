#!/usr/bin/env python3
"""Read one requested SQLite Vault record without loading the database."""

import os
import sqlite3
from pathlib import Path

DEFAULT_DB = Path(
    os.environ.get(
        "FLG_VAULT_DB",
        str(Path.home() / ".factoryline-best/library_merged.db")
    )
).expanduser()

def quote_identifier(value):
    if not value or not value.replace("_", "").isalnum():
        raise ValueError("Invalid SQLite identifier")
    return '"' + value.replace('"', '""') + '"'

class VaultStream:
    def __init__(self, database=None):
        self.database = Path(database or DEFAULT_DB).expanduser()

    def status(self):
        exists = self.database.is_file()
        result = {
            "available": exists,
            "database": str(self.database),
            "tables": [],
            "mode": "read-only",
        }
        if exists:
            result["tables"] = self.tables()
        else:
            result["reason"] = "Configured Vault database was not found"
        return result

    def search(self, query, limit=10, tables=None):
        """Search text columns in the configured database, read-only."""
        if not self.database.is_file():
            return []

        terms = [part for part in str(query).split() if part]
        if not terms:
            return []

        limit = max(1, min(int(limit), 100))
        uri = self.database.resolve().as_uri() + "?mode=ro"
        results = []

        with sqlite3.connect(uri, uri=True, timeout=3) as db:
            db.row_factory = sqlite3.Row
            available = self.tables()
            selected = tables if tables is not None else available

            for table in selected:
                if table not in available:
                    continue

                columns = db.execute(
                    "PRAGMA table_info(" + quote_identifier(table) + ")"
                ).fetchall()
                text_columns = [
                    c["name"] for c in columns
                    if str(c["type"]).upper() in ("TEXT", "VARCHAR", "")
                ]
                if not text_columns:
                    continue

                expressions = []
                params = []
                for term in terms:
                    per_term = []
                    for column in text_columns:
                        per_term.append(
                            "CAST(" + quote_identifier(column) + " AS TEXT) LIKE ?"
                        )
                        params.append("%" + term + "%")
                    expressions.append("(" + " OR ".join(per_term) + ")")

                sql = (
                    "SELECT * FROM " + quote_identifier(table)
                    + " WHERE " + " AND ".join(expressions)
                    + " LIMIT ?"
                )
                params.append(limit - len(results))
                if len(results) >= limit:
                    break

                for row in db.execute(sql, params).fetchall():
                    results.append({
                        "source": "vault-stream",
                        "table": table,
                        "record": dict(row),
                    })
                    if len(results) >= limit:
                        break

        return results

    def tables(self):
        if not self.database.is_file():
            return []
        uri = self.database.resolve().as_uri() + "?mode=ro"
        with sqlite3.connect(uri, uri=True, timeout=3) as db:
            rows = db.execute(
                "SELECT name FROM sqlite_master "
                "WHERE type='table' AND name NOT LIKE 'sqlite_%' "
                "ORDER BY name"
            ).fetchall()
        return [r[0] for r in rows]

    def get_one(self, table, record_id, key=None):
        if not self.database.is_file():
            raise FileNotFoundError("Vault database not found")

        uri = self.database.resolve().as_uri() + "?mode=ro"

        with sqlite3.connect(uri, uri=True, timeout=3) as db:
            db.row_factory = sqlite3.Row

            columns = db.execute(
                "PRAGMA table_info(" + quote_identifier(table) + ")"
            ).fetchall()

            if not columns:
                raise ValueError("Table not found")

            if key is None:
                primary = [c["name"] for c in columns if c["pk"]]
                if len(primary) != 1:
                    raise ValueError(
                        "Specify a key column; table has no single primary key"
                    )
                key = primary[0]

            names = {c["name"] for c in columns}
            if key not in names:
                raise ValueError("Key column not found")

            sql = (
                "SELECT * FROM " + quote_identifier(table) +
                " WHERE " + quote_identifier(key) + " = ? LIMIT 1"
            )

            row = db.execute(sql, (record_id,)).fetchone()
            return dict(row) if row else None
