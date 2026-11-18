# The nf API (engine SDK for plugins)

Goal: plugin source compiles unchanged for macOS and Windows (and later Linux). Plugin code never contains an address, a vtable index, a structure offset in hex, a calling-convention attribute, or a platform header.

## 1. Headers (to create under `core/include/nf/`)
- `nf.h`: everything below; includes `nf_platform.h` (per-OS inline helpers) and `nf_abi.h` (game ABI types).
- `nf_abi.h`: `GameString`, `GameVec<T>`, `GameKey`, `Fixed` helpers.
- `nf_hook.h`: macros for hooks and commands.
Existing `mk_sdk.h` / `modkit.h` stay for macOS compatibility during M1 and are removed at the end of M1 when all plugins use `nf.h`.

## 2. Identity and resolution
```cpp
namespace nf {
  uintptr_t image_base();                 // base of the game image in this process (RVA + base = address)
  uintptr_t fn_addr(const char *id);      // resolved address of a logical function; 0 if unresolved (the loader disables plugins that need it before this can happen)
  uintptr_t off(const char *id);          // resolved structure offset (bytes)
  uintptr_t global_addr(const char *id);  // address of a global
  bool      has(const char *id);          // for optional features: resolved?
}
```
Ids are lowercase dotted names: `<area>.<name>`; areas: `ship`, `airbase`, `wing`, `combat`, `ui`, `cmd`, `console`, `state`, `country`, `flag`, `nav`. A plugin lists the ids it needs in `plugin.json` (`needs.functions`, `needs.offsets`, `needs.vtables`, `needs.globals`). A plugin with an unresolved required id is disabled before its code runs (`03-resolver-and-selftests.md`).

## 3. Reading memory
```cpp
namespace nf {
  bool read(uintptr_t addr, void *out, size_t n);            // never faults: false on an unreadable address
  template<class T> bool read(uintptr_t addr, T *out);
  template<class T> T read_or(uintptr_t addr, T fallback);
  bool ptr_ok(uintptr_t v);                                  // plausible heap pointer (aligned, in user space, not in the image)
  bool in_image_code(uintptr_t v);                           // inside the executable's code section
  template<class T> bool read_field(uintptr_t obj, const char *off_id, T *out);   // obj + off(id)
}
```
Backend: macOS `mach_vm_read_overwrite`; Windows a guarded copy (`__try`/`ReadProcessMemory` on self); Linux `process_vm_readv` or a signal-guarded copy.

## 4. Calling game functions
```cpp
template<class R, class... A> R nf::call(const char *id, A... args);
```
Applies the platform convention (System V on macOS and Linux, Microsoft x64 on Windows). `args` are integers, pointers, enums and doubles as declared; structs by value are not supported (use pointers). Example replacing today's `((int(*)(long))(addr))(base)`:
```cpp
int slots = nf::call<int>("airbase.slots", base);
```
The first call of an id caches the typed pointer. Calls from a thread other than the game's main thread are the plugin's responsibility (document in the plugin README).

## 5. Hooks
```cpp
NF_ORIG(ui_fleet_click, uintptr_t, (uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t));
NF_HOOK(ui_fleet_click, "ui.fleet_click", uintptr_t, (uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f)) {
    ...
    return nf_orig_ui_fleet_click(a, b, c, d, e, f);
}
```
- The first macro argument is a C++ identifier, the second the logical function id.
- The backend generates the entry stub and trampoline. The hook function itself is a normal function in the platform's own convention; plugin code does not mention it.
- Unknown signature: use the six-integer pass-through form above. On Windows only the first four are in registers; the other two come from the caller's stack. The stub forwards the six values; if the real function takes fewer arguments the extra ones are ignored by the callee. Never use the pass-through form for functions that take floating point arguments or return structures through a hidden pointer unless the signature is declared exactly (document each exception).
- Known signature: declare it exactly (`void`, `int`, `bool`, pointers, `double`); the backend builds a faithful stub.
- A hook runs on the game's threads. No blocking calls, no unbounded logging, no exceptions out of the hook.

## 6. Strings and containers at the game boundary
```cpp
struct nf::GameString { /* layout chosen per ABI: macOS libc++ 24 bytes, MSVC 32 bytes */ };
void nf::set_text(uintptr_t textbox, const char *utf8);   // wraps the game's text setter, builds the right string
std::string nf::get_text(const GameString &s);            // copy out
template<class T> struct nf::GameVec { T *data; int32 size; int32 cap; };   // the game's own array type (layout from the binding: element size and the field offsets)
```
Rules: plugin code may use `std::string` and `std::vector` internally; it must never pass them to the game or reinterpret game memory as them. Existing uses to migrate: `std::string` passed to `FUN_1029624a0` in `ui_base_refresh`; strings read with `rstr14` in the combat code; `std::string` assignment in `mk_core.cc` for the console table (core code, handled per platform).

## 7. Console commands and the playset
```cpp
NF_COMMAND(id, "mk_name", "help", nf::NoArgs) { reply.say("..."); }
nf::enabled_mods() -> const std::vector<std::string>&        // names and file stems of enabled mods
nf::user_dir() -> std::string                                 // the game's user directory for this OS
```
`mk_core` registers commands by cloning an existing command record; on Windows the equivalent record layout comes from the binding (`console.record_size`, `console.table`).

## 8. Logging and settings
`nf::log("P10 ...")` (same format as `mk_log`; the file is `modkit.log` on macOS, `nf.log` next to the DLL on Windows). Settings: `nf::setting_double("MK_BETA", 1.0)` and `setting_str`, `setting_bool`: read from the environment first, then the plugin's `settings.json` (added in a later step). Plugins stop calling `getenv` directly.

## 9. What stays out of the API
Anything that depends on the game's data model but not on the platform (doctrine formulas, ship scanning) remains plugin code, using `nf::read_field` with offset ids. Only the platform and the address/offset knowledge move.

## 10. Migration rules for existing plugin code (M1)
1. Every numeric literal that is an address (`0x10...`) becomes a function, global or vtable id.
2. Every structure offset literal used on a game object becomes `nf::off("<class>.<field>")`, even when it appears many times (one id per field).
3. `typedef ... fn; ((fn)(addr + slide))(...)` becomes `nf::call<R>(id, ...)`.
4. `rd(...)` helpers become `nf::read`. `mk_slide()` disappears from plugin code.
5. `MK_HOOK/MK_ORIG` become `NF_HOOK/NF_ORIG` with an id; `hooks.tsv` is deleted when a plugin has no raw addresses left (ids resolve from the binding).
6. A grep test in `./hoi4nf test` fails the build if a plugin source contains `0x1[0-9a-f]{8}` or `mk_slide`.
Mapping from the current literals to ids is produced semi-automatically: a script lists every distinct literal with its file and line and proposes an id; a human names them. Keep the mapping table in `plugins/<id>/ids.md`.
