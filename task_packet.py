"""Export local source excerpts and their files for a specific coding task."""

import argparse
import json
from pathlib import Path

from code_library import ROOT, SUFFIXES, belongs, search_code, source_files, topics
from sdk_library import environment, search_api


def collect(query, install=None, framework=None, limit=8):
    if not 1 <= limit <= 20:
        raise ValueError("limit must be 1..20")
    search = search_code(query, limit=limit, framework=framework, sources_only=True)
    if not search["matches"]:
        search = search_code(query, limit=limit, framework=framework)
    entries, seen = [], set()
    for hit in search["matches"]:
        # Match offsets come from the current index, not an inferred symbol location.
        lines = (ROOT / hit["path"]).read_text(encoding="utf-8-sig").splitlines()
        start, end = hit["start_line"], hit["end_line"]
        entries.append({"origin": "library", "path": hit["path"],
                        "start_line": start, "end_line": end,
                        "code": "\n".join(lines[start-1:end]),
                        "related_paths": sorted({p for t in topics() if belongs(hit["path"], t)
                                                  for p in t["paths"] if p != hit["path"]})})
        seen.add(hit["path"])
    # Include linked source, not just prose explaining it. Keep original paths.
    related = list(dict.fromkeys(p for t in topics()
                   if any(belongs(h["path"], t) for h in search["matches"])
                   for p in t["paths"]))
    expanded = []
    for relative in related:
        if (ROOT / relative).is_dir():
            expanded.extend(p.relative_to(ROOT).as_posix() for p in source_files(ROOT)
                            if p.relative_to(ROOT).as_posix().startswith(relative.rstrip("/") + "/"))
        else:
            expanded.append(relative)
    related = list(dict.fromkeys(expanded))
    for relative in related:
        path = (ROOT / relative).resolve()
        if (relative in seen or path.suffix.lower() in {".md", ".json"}
                or path.suffix.lower() not in SUFFIXES or not path.is_relative_to(ROOT)
                or not path.is_file() or path.stat().st_size > 2 * 1024 * 1024):
            continue
        lines = path.read_text(encoding="utf-8-sig").splitlines()
        entries.append({"origin": "library", "path": relative,
                        "start_line": 1, "end_line": min(len(lines), 100),
                        "code": "\n".join(lines[:100]), "related_paths": []})
        seen.add(relative)
        if len(seen) >= limit + 12:
            break
    env = None
    if install:
        env = environment(install)
        # Search each explicit identifier separately; don't translate user prose into fake APIs.
        import re
        identifiers = list(dict.fromkeys(re.findall(r"[A-Za-z_][A-Za-z0-9_]{2,}", query)))[:12]
        sdk_seen = set()
        for term in identifiers:
            for hit in search_api(term, limit=3, install=install, docs=True)["matches"]:
                key = (hit["relative_path"], hit["start_line"])
                if key in sdk_seen:
                    continue
                sdk_seen.add(key)
                lines = Path(hit["path"]).read_text(encoding="utf-8-sig").splitlines()
                entries.append({"origin": "sdk", "path": hit["relative_path"],
                    "start_line": hit["start_line"], "end_line": hit["end_line"],
                    "code": "\n".join(lines[hit["start_line"]-1:hit["end_line"]]),
                    "related_paths": []})
    for entry in entries:
        entry["contexts"] = [{k: t[k] for k in ("id", "framework", "sdk", "game_builds", "runtime")}
                             for t in topics() if entry["origin"] == "library" and belongs(entry["path"], t)]
    return {"format": 1, "request": query, "environment": env,
            "framework_filter": framework, "sources": entries}


def export_packet(packet, output, install=None):
    output = Path(output).resolve()
    output.mkdir(parents=True, exist_ok=False)
    roots = {"library": ROOT, "sdk": Path(install).resolve() if install else None}
    copied = set()
    total = 0
    for entry in packet["sources"]:
        key = (entry["origin"], entry["path"])
        origin = roots[entry["origin"]]
        source = (origin / entry["path"]).resolve()
        if not source.is_relative_to(origin):
            raise ValueError("Source path escapes root")
        relative = Path("sources") / entry["origin"] / entry["path"]
        entry["file"] = relative.as_posix()
        if key in copied:
            continue
        data = source.read_bytes()
        lines = data.decode("utf-8-sig").splitlines()
        if "\n".join(lines[entry["start_line"]-1:entry["end_line"]]) != entry["code"]:
            raise ValueError(f"Source changed since search: {entry['path']}")
        total += len(data)
        if len(data) > 2 * 1024 * 1024 or total > 16 * 1024 * 1024:
            raise ValueError("Source packet exceeds text limits")
        target = output / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
        copied.add(key)
    (output / "task.json").write_text(json.dumps(packet, ensure_ascii=False, indent=2), encoding="utf-8")
    text = ["# 任务", "", packet["request"], "", "## 环境", "",
            json.dumps(packet["environment"], ensure_ascii=False, indent=2), "",
            "## 源码", ""]
    for entry in packet["sources"]:
        text.extend([f"### {entry['origin']}/{entry['path']}:{entry['start_line']}", "",
                     f"原文件 `{entry['file']}`，下列片段为第 {entry['start_line']}–{entry['end_line']} 行。",
                     json.dumps(entry["contexts"], ensure_ascii=False), "", "````", entry["code"], "````", ""])
    text.extend(["## 执行边界", "",
                 "先按任务读取对应原文件及调用方。片段是检索结果，不自动构成迁移方案。",
                 "使用目标 SDK 的真实声明；找不到实现或依赖时指出缺少的文件，不编造接口。",
                 "不要直接套用其他框架或构建的地址、结构与动作流程。保留已有用户修改。"])
    (output / "TASK.md").write_text("\n".join(text), encoding="utf-8")
    return {"output": str(output), "files": len(copied), "excerpts": len(packet["sources"])}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("query")
    parser.add_argument("--install")
    parser.add_argument("--framework")
    parser.add_argument("--limit", type=int, default=8)
    parser.add_argument("--out", required=True)
    args = parser.parse_args()
    try:
        result = export_packet(collect(args.query, args.install, args.framework, args.limit),
                               args.out, args.install)
    except (OSError, ValueError) as ex:
        parser.exit(1, str(ex) + "\n")
    print(json.dumps(result, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
