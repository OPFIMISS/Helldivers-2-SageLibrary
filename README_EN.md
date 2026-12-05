# Helldivers 2 SageLibrary

Use `python code_library.py search "MDL" --framework 0.4` for local code/case search. See [Code Search](docs/code-search.md) for environment filters, bounded excerpts and symptom matching. MCP adds `search_code`, `get_code` and `diagnose`; existing `search_fields` remains available. HellForge 0.5 material is a pinned migration plan, not a compatibility claim.

[中文](README.md) · [Skill Index](skills/README.md) · [Offline Field Query](docs/field-query-en.md)

A task-oriented collection of HellForge modding references and reusable source examples. Most cases target HellForge 0.4 / SDK16; a mod pack version such as 0.8 is not the framework version.

| Task | Entry |
| --- | --- |
| Find implementation notes and troubleshooting cases | [Skill index](skills/README.md) |
| Stratagems, weapons, targeting, cameras and HUD | [Stratagem skill](skills/helldivers2-hellforge-stratagem/SKILL.md) |
| Equipment modules without occupying the backpack slot | [Module skill](skills/helldivers2-hellforge-modules/SKILL.md) |
| BSL Lua, MDL migration and HUD compatibility | [Lua mod skill](skills/helldivers2-lua-mod/SKILL.md) |
| Models, skeletons and asset patches | [Asset skill](skills/helldivers2-hellforge04-assets/SKILL.md) |
| Search existing decoded data | [Query tool guide](docs/field-query-en.md) |

The legacy decoded-field CLI remains unchanged; local code search complements it and the HellForge SDK/runtime interfaces. Check each reference for supported builds and actual verification status.

Keep this homepage stable. Update topic references and source examples for individual fixes; update the index only when adding a topic. Git history serves as the change log. Game assets, memory dumps and complete commercial models are not included.
