# GameBOX Local Sources

Official Windows x64 source adapter. The GameBOX host keeps the library, per-game source records, store associations and play history. This plugin resolves local paths and starts the game selected by the user. It requires the GameBOX Qt 6.8 Core runtime.

## API 1

One UTF-8 JSON-RPC 2.0 request per process via stdin. The response is written to stdout. Only pass trusted local selections to launch.

- `initialize` returns the platform and API version.
- `inspect` takes `path` and resolves an absolute EXE path, file URI, Windows shell shortcut, Steam Internet shortcut or numeric Steam rungameid URL. Returns `executable_path`, `arguments`, `working_directory` and optionally `source_type`.
- `launch` takes `path`, optional raw Windows `arguments` and an optional absolute `working_directory`. Returns `launched` on success. Steam targets use their registered protocol handler and reject additional arguments.
- Validation and launch failures return a result with an `error` message.

## Build and test

Use MSVC 2022, Qt 6.8 x64 and Python 3. Add the Qt bin folder to PATH. The test creates a temporary shortcut to the Python interpreter and launches a local test script. It does not start Steam.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DCMAKE_PREFIX_PATH=$env:QTDIR"
cmake --build build --config Release
python test_package.py build/Release/local/plugin.exe
cpack --config build/CPackConfig.cmake -C Release -B build
```
