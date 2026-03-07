# Commit Message Instructions

## Format

Follow the [Conventional Commits](https://www.conventionalcommits.org/) specification:

```
<type>(<scope>): <short summary>

<optional body>
```

### Types

- **feat**: A new feature
- **fix**: A bug fix
- **refactor**: Code change that neither fixes a bug nor adds a feature
- **docs**: Documentation only changes
- **style**: Formatting, missing semicolons, etc. (no code change)
- **test**: Adding or updating tests
- **build**: Changes to the build system or dependencies (CMake, CPM, etc.)
- **ci**: CI configuration changes
- **chore**: Other changes that don't modify source or test files

### Scope

Use the area of the codebase affected, e.g. `dsp`, `ui`, `params`, `cmake`, `synth`.

### Summary

- Use the imperative mood ("add feature" not "added feature")
- Don't capitalize the first letter
- No period at the end
- Keep it under 72 characters

## Rules

- Do NOT include messages about updating or incrementing the build number. The build number is auto-incremented by the build system and changes to `cmake/BuildNumber.txt` should not be mentioned.
- Focus on the meaningful change, not generated artifacts.
