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

