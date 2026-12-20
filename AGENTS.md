# Agent Instructions (PinglyMotion)

Read and follow [CLAUDE.md](CLAUDE.md) — it is the single shared rulebook for all AI agents (Claude, Antigravity, Codex, etc.) working on `pingledingle-tech/PinglyMotion`.

Quick reminders:
- Check open PRs (`gh pr list`) and `python3 tools/work.py list` before starting anything.
- Work packages live in `docs/packages/` (`WP-*.md` and `PARKED.md`); beta test checklists live in `docs/testing/next-beta.md`.
- Second Life scripts (LSL, SLua, RLV) or animations: read `tools/agent/AI_START_SL.md` first.
- Always create `docs/work/<branch>.md` + open a Draft PR immediately, run `python3 tools/work.py check`, and run `python3 tools/check_privacy.py origin/main HEAD` before pushing.
