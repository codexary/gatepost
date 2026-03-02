English | [简体中文](CONTRIBUTING.zh-CN.md)

# Contributing

Keep each pull request focused on one change. Include its tests and documentation, and update English and Chinese guides together.

## Branches and commits

Name branches `<type>/<topic>`, using a short, hyphenated topic, for example `fix/ticket-lookup`.

Use commit subjects of the form `type(scope): summary`. Use `feat`, `fix`, `test`, `docs`, `style`, `chore`, `perf`, `refactor` or `revert` for the type. Name the affected area in the scope, such as `gated`, `libgate` or `repo`. Write the summary in the imperative, for example `fix(gated): reject unknown tickets`.

## Before opening a pull request

Install Docker and run these commands from the repository root. Rebuild the image so that it matches the current checkout:

```sh
./scripts/dev.sh build-image
./scripts/dev.sh shell
```

Inside that build container, configure, build and test all four presets from `CMakePresets.json`:

```sh
for preset in debug release asan tsan; do
    cmake --preset "$preset" &&
    cmake --build --preset "$preset" &&
    ctest --preset "$preset" --output-on-failure || exit "$?"
done
```

The `debug` and `release` presets check both build configurations; `asan` checks address and undefined behaviour errors, and `tsan` checks data races. The container shell supplies the permissions needed by the diagnostic tools.

In the same container, check C sources and headers with the image's clang-format and the repository's `.clang-format`. Exclude Git metadata, build output and third-party code:

```sh
find . -type d \( -name .git -o -name build -o -name third_party \) -prune -o \
    -type f \( -name '*.c' -o -name '*.h' \) \
    -exec clang-format --dry-run -Werror {} +
```

Fix any failures and rerun the affected checks. Once all checks pass, leave the container with `exit`. In the pull request, explain the reason for the change, what changed and the commands and results used to verify it.

## Review and merge

Request review according to the responsibilities in [the team guide](docs/team.md) and the path rules in `CODEOWNERS`. Obtain at least one approval from an owner of each touched area; if several areas are affected, involve each area's owner. Include the relevant security, network or operations owner when the change affects those responsibilities.

All required CI checks must be green before merge. CI runs on pull requests only, not on branch pushes. Local checks are required before opening the pull request.
