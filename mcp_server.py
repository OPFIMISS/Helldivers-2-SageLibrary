"""Optional read-only MCP entry point using the official SDK."""

import json
import os
import sqlite3

from code_library import search_code as code_search, get_code as code_get, diagnose as code_diagnose
from sagelib import DEFAULT_DB, query
from sdk_library import search_api as sdk_search, environment as sdk_environment


def main():
    try:
        from mcp.server.fastmcp import FastMCP
    except ImportError:
        from mcp.server.mcpserver import MCPServer as FastMCP

    server = FastMCP("Helldivers 2 SageLibrary")
    game_root = os.environ.get("SAGELIB_GAME_ROOT")

    @server.tool()
    def search_fields(query_text: str, limit: int = 20) -> str:
        """Find decoded HD2 fields by name, 64-bit hash, damage:ID or projectile:ID.

        Results explicitly label historical or stale evidence; do not assume matches
        represent current-game semantics or a confirmed weapon-to-damage binding.
        """
        try:
            result = query(DEFAULT_DB, query_text, game_root=game_root, limit=limit)
        except (OSError, ValueError) as error:
            result = {"error": str(error)}
        return json.dumps(result, ensure_ascii=False)

    def library_call(function, **kwargs):
        try:
            result = function(**kwargs)
        except (OSError, ValueError, sqlite3.Error) as error:
            result = {"error": str(error)}
        return json.dumps(result, ensure_ascii=False)

    @server.tool()
    def search_code(query_text: str, limit: int = 8, framework: str = "",
                    runtime: str = "", status: str = "", sdk: int = 0,
                    game_build: str = "", sources_only: bool = False) -> str:
        """Find HellForge/BSL code and cases, filtered by framework/runtime/evidence.

        Returns repository paths, anchors, excerpts and dependencies/verification notes.
        Framework is e.g. 0.4 or 0.5, not the weapon pack's version.
        """
        return library_call(code_search, query_text=query_text, limit=limit,
                            framework=framework, runtime=runtime, status=status,
                            sdk=sdk or None, game_build=game_build, sources_only=sources_only)

    @server.tool()
    def collect_task_sources(query_text: str, limit: int = 8, framework: str = "") -> str:
        """Collect exact code excerpts, original paths and linked source for a coding task.

        No migration assistant required. Optional installed SDK comes from
        SAGELIB_HELLFORGE_ROOT. Reads files only; does not export or execute code.
        """
        from task_packet import collect
        return library_call(collect, query=query_text, limit=limit,
                            framework=framework or None,
                            install=os.environ.get("SAGELIB_HELLFORGE_ROOT"))

    @server.tool()
    def get_environment() -> str:
        """Read HellForge framework, engine, game build and SDK from configured local installation.

        Requires SAGELIB_HELLFORGE_ROOT. Does not access login data or game memory.
        """
        return library_call(sdk_environment)

    @server.tool()
    def search_api(query_text: str, limit: int = 8, docs: bool = False) -> str:
        """Find exact symbols/declarations in configured installed HellForge SDK, optionally docs.

        All query words must match a line. Returns current metadata and bounded excerpts.
        A declaration or content macro does not establish runtime compatibility.
        """
        return library_call(sdk_search, query_text=query_text, limit=limit, docs=docs)

    @server.tool()
    def get_code(path: str, anchor: str = "", before: int = 8, after: int = 60) -> str:
        """Read a bounded source excerpt by repository path and symbol/heading text.

        Also returns related implementation paths and verification/dependency notes.
        Only repository source and documentation are allowed; generated directories are excluded.
        This endpoint cannot read game files or arbitrary repository files.
        """
        return library_call(code_get, path=path, anchor=anchor, before=before, after=after)

    @server.tool()
    def diagnose(symptom: str, limit: int = 5, framework: str = "") -> str:
        """Match symptoms/log fragments to known causes and focused next checks.

        Suggestions are evidence candidates, not proof of the current failure's cause.
        """
        return library_call(code_diagnose, symptom=symptom, limit=limit, framework=framework)

    @server.tool()
    def hellforge_lookup(action: str, q: str = "", kind: str = "", unit: str = "",
                         limit: int = 8, offset: int = 0, file: str = "", line: int = 1) -> str:
        """Read the indexed local HellForge SDK, MOD source, game resources and skeletons.
        Use brief first for player descriptions in Chinese. It returns acceptance criteria,
        past mistakes, current FieldSupport source lines, test coverage and in-game checks.
        Start with sdk for Clang signatures, struct layouts, comments, related types,
        usage and MOD examples. Use q="HfApi.load_package", "游戏线程" or kind="kit".
        Use needs with an installed MOD folder name to map its SDK dependencies to source lines.
        Use compare for Wiki attack stats (e.g. q="火焰 推力>=5 拆毁>=10", kind="spray").
        Use combat for Chinese mechanics and vanilla donors, audit for a read-only MOD
        source scan (q=installed folder name), report for FieldLab offline tests and
        historical runtime evidence. Use status for versions, find for a combined search,
        symbol for definitions, refs
        for literal uses, read with an indexed file and line, asset for names/IDs/archives,
        bone with optional unit (e.g. LAS-98) and q (e.g. muzzle), links or used-by for
        resource IDs. kind selects a symbol or asset type. Offsets are zero-based.
        Candidate links are byte matches. Definitions and examples are not gameplay tests.
        """
        from hf import query as lookup
        return library_call(lookup, action=action, q=q, kind=kind, unit=unit,
                            limit=limit, offset=offset, file=file, line=line)

    server.run(transport="stdio")


if __name__ == "__main__":
    main()
