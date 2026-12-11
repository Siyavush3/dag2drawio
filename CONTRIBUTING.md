# Contributing

Thank you for helping. Issues and pull requests are welcome in English or Russian.

## Report a problem

The best report has:

1. The command you ran, or the options you chose in the app.
2. A small `.py` or `.sql` file that shows the problem. Remove secrets and
   internal names first.
3. What the diagram shows and what you expected.
4. The output of `dag2drawio --version`.

## Build and test

The app needs Qt 6 (or Qt 5.15) with Widgets. Without Qt only the command line
tool is built. Developer notes in Russian: [docs/ru/development.md](docs/ru/development.md).

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   # -DCMAKE_PREFIX_PATH=<Qt dir> if CMake cannot find Qt
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Rules for code

- The core (`src/core`) and the command line tool use C++17 and the standard
  library only. Qt is used only in `src/gui`. Do not add other dependencies.
  The tool must stay small and work on old PCs with little memory.
- Never execute or import user code. The analysis must stay static.
- Never add network access.
- Add a test in `tests/test_main.cpp` for each parser change. Most tests feed a
  small code sample to `analyzePython` or `analyzeSql` and check the result.
- If a change affects the diagram, run the tool on `examples/` and open the
  result in draw.io. Update `docs/examples.drawio` when the output changes.
- New interface text goes through `L("...")`. Add the Russian translation to
  `src/gui/i18n.cpp`.
- Format code with `clang-format` (the style is in `.clang-format`).

## Where things are

| File | What it does |
|---|---|
| `src/core/sql.cpp` | SQL lexer and statement analysis |
| `src/core/python.cpp` | Python tokenizer, parser and symbolic interpreter |
| `src/core/app.cpp` | File scanning and graph building |
| `src/core/layout.cpp` | Layered layout |
| `src/core/render.cpp` | draw.io, Mermaid and JSON output |
| `src/cli/main.cpp` | Command line tool |
| `src/gui/mainwindow.cpp` | App window, settings, background run, self-test |
| `src/gui/diagramview.cpp` | Diagram preview (QGraphicsView) |
| `src/gui/i18n.cpp` | Russian translation of the interface |
| `packaging/windows/dag2drawio.iss` | Inno Setup installer |

## Releases

1. Update the version in `CMakeLists.txt` and add a section to `CHANGELOG.md`.
2. Commit, then push a tag: `git tag v1.2.3 && git push origin v1.2.3`.
3. The `release` workflow builds all packages and creates the GitHub release.
