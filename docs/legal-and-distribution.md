# Legal and distribution notes (not legal advice)

- This folder contains no game code and no game data. It contains source code written for this project, function addresses and class layouts derived by analysing the executable you own, and documentation.
- `defines_storage.h` and the hook files are derived from the executable (addresses and offsets). They are facts about a specific build, not copies of code. Treat them as the most sensitive part when deciding what to publish.
- The patched executable and the mirrored game root are made locally from the user's own install. Never publish `build/`.
- Intended distribution model if you ever share: source of the tool and plugins plus an installer script that builds the local copy; the user supplies the game. Do not publish a patched executable.
- Check the Paradox terms of service and modding policy before publishing. Modifying the executable is outside what the game's mod system supports; multiplayer and achievements can be affected (the game checks checksums). The README states single player only.
- Do not describe or bypass Steam/DRM; nothing here does.
- Keep the submod (data and interface, a normal mod) separate from the tool. The submod can be published through the normal channels; the tool needs its own explanation page.
