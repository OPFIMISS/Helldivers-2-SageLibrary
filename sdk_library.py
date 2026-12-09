"""Read installed HellForge declarations, never game memory or account data."""

import json
import os
import re
from functools import lru_cache
from pathlib import Path


def installation(install=None):
    value = install or os.environ.get("SAGELIB_HELLFORGE_ROOT")
    if not value:
        raise ValueError("Set SAGELIB_HELLFORGE_ROOT or pass --install with the HellForge folder")
    root = Path(value).expanduser().resolve()
    header = root / "app/sdk/hellforge_mod.h"
    if not header.is_file() or not header.resolve().is_relative_to(root):
        raise ValueError("Not a HellForge installation: app/sdk/hellforge_mod.h is missing")
    return root


def local_file(root, relative):
    path = (root / relative).resolve()
    if not path.is_relative_to(root):
        raise ValueError("Installed SDK path escapes the selected installation")
    return path


def environment(install=None):
    root = installation(install)
    def record(relative):
        path = local_file(root, relative)
        return json.loads(path.read_text(encoding="utf-8-sig")) if path.is_file() else {}
    app = record("app/app-build.json")
    engine = record("app/engine.json")
    header = local_file(root, "app/sdk/hellforge_mod.h").read_text(encoding="utf-8-sig")
    sdk = re.search(r"^#define\s+HF_MOD_SDK_VERSION\s+(\d+)", header, re.M)
    return {
        "install": str(root), "framework": app.get("version"),
        "app_commit": app.get("commit"), "engine": engine.get("version"),
        "engine_commit": engine.get("commit"), "game_build": engine.get("build"),
        "sdk": int(sdk[1]) if sdk else None,
        "cli_present": local_file(root, "app/cli/HellForge.Cli.exe").is_file(),
        "evidence": "Installed metadata and headers; not a live capability or gameplay test.",
    }


@lru_cache(maxsize=32)
def read_lines(path, mtime, size):
    # Metadata invalidates the cache; do not hash or unpack game archives for a declaration query.
    return tuple(Path(path).read_text(encoding="utf-8-sig").splitlines())


def search_api(query_text, limit=8, install=None, docs=False):
    if not 1 <= limit <= 30:
        raise ValueError("limit must be between 1 and 30")
    terms = list(dict.fromkeys(re.findall(r"[\w]+", query_text.casefold())))
    if not terms:
        raise ValueError("query must contain a symbol or words")
    root = installation(install)
    sdk = local_file(root, "app/sdk")
    paths = list(sdk.glob("hellforge_*.h"))
    if docs and (sdk / "docs").is_dir():
        paths.extend((sdk / "docs").rglob("*.md"))
    hits = []
    exact_symbol = re.compile(r"(?<!\w)" + re.escape(query_text.strip()) + r"(?!\w)", re.I)
    for path in sorted(paths):
        path = local_file(root, path.relative_to(root))
        stat = path.stat()
        if stat.st_size > 4 * 1024 * 1024:
            continue
        lines = read_lines(str(path), stat.st_mtime_ns, stat.st_size)
        for at, line in enumerate(lines):
            folded = line.casefold()
            if not all(term in folded for term in terms):
                continue
            score = int(bool(exact_symbol.search(line))) * 10
            score += int(line.lstrip().startswith(("#define", "typedef"))) * 2
            score += int("(*" in line) * 2
            hits.append((-score, path, at, lines))
    hits.sort(key=lambda hit: (hit[0], str(hit[1]), hit[2]))
    results = []
    for _, path, at, lines in hits[:limit]:
        first, last = max(0, at - 4), min(len(lines), at + 9)
        results.append({
            "path": str(path), "relative_path": path.relative_to(root).as_posix(),
            "match_line": at + 1, "declaration": lines[at].strip(),
            "start_line": first + 1, "end_line": last,
            "code": "\n".join(f"{i + 1}: {lines[i]}" for i in range(first, last)),
        })
    return {"query": query_text, "environment": environment(root), "total": len(hits),
            "matches": results, "scope": "Installed SDK declarations" + (" and SDK docs" if docs else ""),
            "warning": "A declared content ID or API is not proof its resources or runtime behavior work."}
