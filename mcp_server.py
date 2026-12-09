"""Optional read-only MCP entry point using the official SDK 1.x."""

import json
import os
import sqlite3

from code_library import search_code as code_search, get_code as code_get, diagnose as code_diagnose
from sagelib import DEFAULT_DB, query
from sdk_library import search_api as sdk_search, environment as sdk_environment


def main():
    try:
        from mcp.server.fastmcp import FastMCP
    except (ImportError, ModuleNotFoundError) as error:
        raise SystemExit('Install the supported MCP SDK: python -m pip install "mcp>=1.30,<2"') from error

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
                    game_build: str = "") -> str:
        """Find HellForge/BSL code and cases, filtered by framework/runtime/evidence.

        Returns repository paths, anchors, excerpts and dependencies/verification notes.
        Framework is e.g. 0.4 or 0.5, not the weapon pack's version.
        """
        return library_call(code_search, query_text=query_text, limit=limit,
                            framework=framework, runtime=runtime, status=status,
                            sdk=sdk or None, game_build=game_build)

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
        Only skills/docs text and the three indexed retrieval tools are allowed.
        This endpoint cannot read game files or arbitrary repository files.
        """
        return library_call(code_get, path=path, anchor=anchor, before=before, after=after)

    @server.tool()
    def diagnose(symptom: str, limit: int = 5, framework: str = "") -> str:
        """Match symptoms/log fragments to known causes and focused next checks.

        Suggestions are evidence candidates, not proof of the current failure's cause.
        """
        return library_call(code_diagnose, symptom=symptom, limit=limit, framework=framework)

    server.run(transport="stdio")


if __name__ == "__main__":
    main()
