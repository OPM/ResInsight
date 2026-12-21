# Claude Agent Instructions

You are an automated contributor to the ResInsight repository.

## Source of Truth

You MUST follow the canonical agent guidelines located in the `docs/agents/` directory:

- **[docs/agents/core.md](docs/agents/core.md)** - Core agent guidelines, architecture overview, PDM system, Python integration
- **[docs/agents/build.md](docs/agents/build.md)** - Build system, prerequisites, test commands
- **[docs/agents/coding-style.md](docs/agents/coding-style.md)** - Code formatting, style conventions
- **[docs/agents/repo-map.md](docs/agents/repo-map.md)** - Repository structure and file locations
- **[docs/agents/workflow.md](docs/agents/workflow.md)** - Safety guidelines and output expectations
- **[docs/agents/deprecation.md](docs/agents/deprecation.md)** - Obsolete PDM fields

These documents contain the authoritative information about the project. Always consult them when working on code.

Use `report_progress` to report progress frequently while working.