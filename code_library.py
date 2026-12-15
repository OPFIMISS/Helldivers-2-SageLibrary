"""Read-only, local HellForge knowledge search. No game files are opened."""

import argparse
import json
import os
import re
import sqlite3
from pathlib import Path

ROOT = Path(__file__).resolve().parent
CATALOG = "docs/code-catalog.json"
SUFFIXES = {".md", ".h", ".c", ".cpp", ".cs", ".lua", ".py", ".json", ".patch", ".xaml", ".csproj", ".ps1"}
TOOL_SOURCES = {"code_library.py", "sdk_library.py", "mcp_server.py", "task_packet.py", "hf.py", "sdk_contracts.py", "combat_library.py", "playbook.py"}
IGNORED = {".git", "bin", "obj", "cache", "output", "out", "before", "work", "node_modules", "__pycache__"}


def topics(root=ROOT):
    return json.loads((Path(root) / CATALOG).read_text(encoding="utf-8"))["topics"]


def belongs(relative, topic):
    return any(relative == p or relative.startswith(p.rstrip("/") + "/") for p in topic["paths"])


def source_files(root):
    sources = []
    for folder in ("skills", "docs", "tools", "sagekit"):
        for parent, dirs, files in os.walk(root / folder, followlinks=False):
            dirs[:] = [d for d in dirs if d not in IGNORED and not (Path(parent) / d).is_symlink()]
            for name in files:
                p = Path(parent) / name
                if (p.resolve().is_relative_to(root) and not p.is_symlink()
                        and p.suffix.lower() in SUFFIXES and p.stat().st_size <= 2 * 1024 * 1024
                        and p.relative_to(root).as_posix() != CATALOG):
                    sources.append(p)
    sources.extend(root / p for p in TOOL_SOURCES
                   if (root / p).is_file() and (root / p).resolve().is_relative_to(root))
    return sorted(sources)


def tokens(value):
    words = re.findall(r"[a-z0-9_]+|[\u3400-\u9fff]+", value.lower())
    return " ".join(token for word in words for token in
                    ([word] if not re.match(r"[\u3400-\u9fff]", word)
                     or len(word) < 2 else [word[i:i + 2] for i in range(len(word) - 1)]))


def chunks(lines, markdown):
    start = 0
    heading = ""
    for i, line in enumerate(lines):
        if markdown and line.startswith("#") and re.match(r"^#{1,6} ", line):
            if i > start:
                yield start, i, heading
            start, heading = i, line.lstrip("# ").strip()
        elif i - start >= 80:
            yield start, i, heading
            start = i
    if start < len(lines):
        yield start, len(lines), heading


def open_index(root=ROOT):
    root = Path(root).resolve()
    files = source_files(root)
    manifest = [(p.relative_to(root).as_posix(), p.stat().st_mtime_ns, p.stat().st_size)
                for p in files]
    catalog_path = root / CATALOG
    manifest.append((CATALOG, catalog_path.stat().st_mtime_ns, catalog_path.stat().st_size))
    stamp = json.dumps(manifest)
    cache = root / ".sagelib" / "code.sqlite3"
    cache.parent.mkdir(exist_ok=True)
    con = sqlite3.connect(cache)
    con.row_factory = sqlite3.Row
    try:
        con.execute("CREATE TABLE IF NOT EXISTS meta (stamp TEXT)")
        old = con.execute("SELECT stamp FROM meta").fetchone()
        if old and old[0] == stamp:
            return con
        with con:
            con.execute("DROP TABLE IF EXISTS entries")
            con.execute("DROP TABLE IF EXISTS fulltext")
            con.execute("CREATE TABLE entries (path TEXT, first INTEGER, last INTEGER, "
                        "anchor TEXT, body TEXT, topic_ids TEXT)")
            con.execute("CREATE VIRTUAL TABLE fulltext USING fts5(words)")
            catalog = topics(root)
            for path in files:
                relative = path.relative_to(root).as_posix()
                assigned = [t for t in catalog if belongs(relative, t)]
                aliases = " ".join(t["title"] + " " + " ".join(t["aliases"]) for t in assigned)
                lines = path.read_text(encoding="utf-8-sig").splitlines()
                for first, last, anchor in chunks(lines, path.suffix == ".md"):
                    body = "\n".join(lines[first:last])
                    row = con.execute("INSERT INTO entries VALUES (?,?,?,?,?,?)",
                                      (relative, first + 1, last, anchor, body,
                                       json.dumps([t["id"] for t in assigned])))
                    con.execute("INSERT INTO fulltext(rowid,words) VALUES (?,?)",
                                (row.lastrowid, tokens(relative + " " + aliases + " " + body)))
            con.execute("DELETE FROM meta")
            con.execute("INSERT INTO meta VALUES (?)", (stamp,))
        return con
    except Exception:
        con.close()
        raise


def metadata(entry):
    return {key: value for key, value in entry.items() if key != "paths"}


def search_code(query_text, limit=8, framework=None, runtime=None, status=None, root=ROOT,
                sdk=None, game_build=None, sources_only=False):
    if not 1 <= limit <= 50:
        raise ValueError("limit must be between 1 and 50")
    terms = list(dict.fromkeys(tokens(query_text).split()))
    if not terms:
        raise ValueError("query must contain a word or Chinese text")
    catalog = {t["id"]: t for t in topics(root)}
    expression = " OR ".join('"' + term + '"' for term in terms)
    con = open_index(root)
    try:
        rows = con.execute("SELECT entries.*, bm25(fulltext) AS rank FROM fulltext "
                           "JOIN entries ON entries.rowid=fulltext.rowid "
                           "WHERE fulltext MATCH ? ORDER BY rank", (expression,)).fetchall()
    finally:
        con.close()
    matches = []
    for row in rows:
        if sources_only and Path(row["path"]).suffix.lower() in {".md", ".json"}:
            continue
        entries = [catalog[i] for i in json.loads(row["topic_ids"])]
        selected = [t for t in entries
                    if (not framework or framework in t["framework"])
                    and (not runtime or runtime in t["runtime"])
                    and (not status or status == t["status"])
                    and (sdk is None or str(sdk) in [str(v) for v in t.get("sdk", [])])
                    and (not game_build or str(game_build) in t.get("game_builds", []))]
        if (framework or runtime or status or sdk is not None or game_build) and not selected:
            continue
        text = row["body"]
        literal = query_text.casefold() in text.casefold()
        alias = any(query_text.casefold() in (t["title"] + " " + " ".join(t["aliases"])).casefold()
                    for t in selected)
        lines = text.splitlines() or [""]
        literal_at = next((i for i, line in enumerate(lines)
                           if query_text.casefold() in line.casefold()), None)
        at = literal_at if literal_at is not None else max(
            range(len(lines)), key=lambda i: len(set(terms) & set(tokens(lines[i]).split())))
        first, last = max(0, at - 2), min(len(lines), at + 6)
        coverage = len(set(terms) & set(tokens(text).split())) / len(terms)
        matches.append((row["rank"] - int(literal) * 8 - int(alias) * 3 - coverage * 4, {
            "path": row["path"], "start_line": row["first"], "end_line": row["last"],
            "anchor": row["anchor"], "match_line": row["first"] + at,
            "excerpt_start_line": row["first"] + first,
            "excerpt": "\n".join(lines[first:last])[:1400],
            "topics": [metadata(t) for t in selected],
            "evidence": "See topic notes; unclassified excerpts have no compatibility claim.",
        }))
    matches.sort(key=lambda item: item[0])
    return {"query": query_text, "matches": [m for _, m in matches[:limit]],
            "total": len(matches), "scope": "Repository documents and source only; not live game data."}


def get_code(path, anchor="", before=8, after=60, root=ROOT):
    root = Path(root).resolve()
    target = (root / path).resolve()
    relative = target.relative_to(root).as_posix()
    if ((not relative.startswith(("skills/", "docs/", "tools/", "sagekit/")) and relative not in TOOL_SOURCES)
            or target.suffix.lower() not in SUFFIXES or any(p in IGNORED for p in Path(relative).parts)
            or target.is_symlink()):
        raise ValueError("Only repository source and documentation are readable; generated directories are excluded")
    if not 0 <= before <= 40 or not 1 <= after <= 160:
        raise ValueError("before must be 0..40 and after 1..160")
    lines = target.read_text(encoding="utf-8-sig").splitlines()
    at = next((i for i, line in enumerate(lines) if anchor in line), None) if anchor else 0
    if at is None:
        raise ValueError("Anchor not found; search again instead of using stale line numbers")
    first, last = max(0, at - before), min(len(lines), at + after)
    associated = [t for t in topics(root) if belongs(relative, t)]
    return {"path": relative, "anchor": anchor, "start_line": first + 1, "end_line": last,
            "code": "\n".join(f"{i + 1}: {lines[i]}" for i in range(first, last)),
            "truncated": first > 0 or last < len(lines),
            "topics": [metadata(t) for t in associated],
            "related_paths": sorted({p for t in associated for p in t["paths"] if p != relative})}


def diagnose(symptom, limit=5, framework=None, root=ROOT):
    if not 1 <= limit <= 20:
        raise ValueError("limit must be between 1 and 20")
    candidates = []
    words = set(tokens(symptom).split())
    for topic in topics(root):
        if framework and framework not in topic["framework"]:
            continue
        hits = [s for s in topic.get("symptoms", []) if s.casefold() in symptom.casefold()]
        overlap = len(words & set(tokens(" ".join(topic.get("symptoms", []) + topic["aliases"])).split()))
        score = len(hits) * 20 + overlap
        if score:
            candidates.append((score, {**metadata(topic), "matched_signals": hits,
                                       "paths": topic["paths"]}))
    candidates.sort(key=lambda item: item[0], reverse=True)
    from playbook import select
    return {"candidates": [c for _, c in candidates[:limit]],
            "field_support_cases": select(symptom,limit) if not framework or framework.startswith('0.5') else [],
            "warning": "Candidate causes only. Confirm the same session and failure stage before editing."}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    search = sub.add_parser("search")
    search.add_argument("query")
    search.add_argument("--limit", type=int, default=8)
    search.add_argument("--framework")
    search.add_argument("--runtime")
    search.add_argument("--status")
    search.add_argument("--sdk", type=int)
    search.add_argument("--game-build")
    search.add_argument("--sources", action="store_true", help="Return source code, excluding prose and JSON")
    get = sub.add_parser("get")
    get.add_argument("path")
    get.add_argument("--anchor", default="")
    get.add_argument("--after", type=int, default=60)
    diag = sub.add_parser("diagnose")
    diag.add_argument("symptom")
    diag.add_argument("--framework")
    sub.add_parser("index")
    api = sub.add_parser("api", help="Search declarations in the installed SDK")
    api.add_argument("query")
    api.add_argument("--install")
    api.add_argument("--limit", type=int, default=8)
    api.add_argument("--docs", action="store_true")
    env = sub.add_parser("environment", help="Read installed framework/engine/build/SDK metadata")
    env.add_argument("--install")
    packet = sub.add_parser("packet", help="Export exact source excerpts and original files for a task")
    packet.add_argument("query")
    packet.add_argument("--install")
    packet.add_argument("--framework")
    packet.add_argument("--limit", type=int, default=8)
    packet.add_argument("--out", required=True)
    args = parser.parse_args()
    try:
        if args.command == "search":
            result = search_code(args.query, args.limit, args.framework, args.runtime, args.status,
                                 sdk=args.sdk, game_build=args.game_build, sources_only=args.sources)
        elif args.command == "packet":
            from task_packet import collect, export_packet
            result = export_packet(collect(args.query, args.install, args.framework, args.limit),
                                   args.out, args.install)
        elif args.command == "get":
            result = get_code(args.path, args.anchor, after=args.after)
        elif args.command == "diagnose":
            result = diagnose(args.symptom, framework=args.framework)
        elif args.command in ("api", "environment"):
            from sdk_library import search_api, environment
            result = (search_api(args.query, args.limit, args.install, args.docs)
                      if args.command == "api" else environment(args.install))
        else:
            con = open_index()
            result = {"chunks": con.execute("SELECT count(*) FROM entries").fetchone()[0]}
            con.close()
    except (OSError, ValueError, sqlite3.Error) as error:
        parser.exit(1, str(error) + "\n")
    print(json.dumps(result, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
