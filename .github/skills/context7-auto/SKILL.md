# Context7 Auto-Fetch

Automatically fetch up-to-date library documentation using Context7 MCP when responding to questions about libraries, frameworks, packages, or SDKs.

## Use This When

- The user asks about a library, framework, or package API
- The user needs setup, configuration, or migration steps for a dependency
- The user asks for code generation that depends on a third-party library

## Workflow

1. Identify the library or framework in the user's question
2. Call `resolve-library-id` to find the Context7 library ID
3. Call `get-library-docs` with the library ID and the user's question
4. Use the returned documentation to ground your answer
5. If you write or change project code, follow the repository's verification instructions: run `scripts/ci-linux.sh` on Linux or `scripts/ci-macos.sh` on macOS, selected using `uname -s`, from the repository root. Use `--help` for prerequisites, fix failures caused by your changes, and rerun. Report blocked or unsupported checks explicitly instead of claiming success. Documentation-only answers do not require these checks.
