# Peace conference commands

Console commands to leave a peace conference whose window got stuck.

**Status:** Implemented, not tested. The plugin loads and is active in the verification runs, but the docs hold no run where the commands were used on a stuck conference.

**Requirements**
- The plugin `peace-safeguard` is always active; it changes nothing unless you type a command.
- Single player.

## How to use
1. Open the game console.
2. The conference window does not respond: type `mk_pc_exit`. It marks your country as done, the same as Confirm and Exit.
3. If it is your turn and you only want to skip: type `mk_pc_pass`.
4. To see the state of the conference, type `mk_pc_status`. The details are written to the game's log file, not shown on screen.
5. If the conference locked after you typed `ai` (AI off), type `ai` again to turn the AI back on.

If no conference is open, the game answers "no peace conference is active".

## How it works
The three commands act on the conference that is currently open. A small observer writes the state of the conference window to the log every few seconds while it is open.

## Tips and common mistakes
- Do not type `ai` during a conference: it can lock the window.
- Type a command only when the console has the focus.

## Not active yet / known limits
- Only the player's country is affected. Not tested in multiplayer, and not supported.

## Console commands
| Command | What it does |
|---|---|
| `mk_pc_exit` | Peace conference stuck? Marks your country as done in the active peace conference (same as Confirm and Exit). |
| `mk_pc_pass` | Peace conference stuck? Passes your country's turn in the active peace conference. |
| `mk_pc_status` | Logs the state of the active peace conference. |
