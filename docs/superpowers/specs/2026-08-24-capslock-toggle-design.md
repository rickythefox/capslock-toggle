# Caps Lock Toggle CLI

Date: 2026-08-24

## Problem

Karabiner remaps the Caps Lock key to Hyper (Command-Shift-Option-Control). Pressed alone it is Escape, or Control-B in Kitty. The physical key can no longer toggle Caps Lock.

Injecting a Caps Lock key event fails: Karabiner remaps it the same way.

## Goal

A local macOS CLI that reads and writes the HID Caps Lock lock state, ignoring the remapped key.

## Non-goals

- Changing Karabiner rules
- Posting key events (`CGEvent`, AppleScript, `hidutil`)
- Accessibility permissions
- Windows or Linux
- A menubar app, daemon, or config file

## CLI

Binary name: `capslock`

```
capslock           toggle, print new state
capslock on        set on, print on
capslock off       set off, print off
capslock status    print current state, no change
```

Stdout on success is exactly `on` or `off` plus a newline.
Arguments are the exact strings `on`, `off`, or `status`. At most one argument. No flags.

Usage on stderr:

```
usage: capslock [on|off|status]
```
Exit 0 on success. Exit 1 on unknown/extra args or any IOKit failure. Failures print one line to stderr. No retries, no fallbacks.

## Implementation

Single C translation unit. Connect to `IOHIDSystem` with `kIOHIDParamConnectType`.

- Read: `IOHIDGetModifierLockState(connect, kIOHIDCapsLockState, &state)`
- Write: `IOHIDSetModifierLockState(connect, kIOHIDCapsLockState, state)`

Toggle is get, then set the inverse. Close the connection on every path.

`kIOMainPortDefault` (not the deprecated `kIOMasterPortDefault`).

## Errors

| Failure | stderr | exit |
|---|---|---|
| unknown arg or extra args | `usage: capslock [on|off|status]` | 1 |
| cannot find/open `IOHIDSystem` | `failed to open IOHIDSystem` | 1 |
| get/set returns an error | `failed to get/set caps lock` | 1 |

## Layout

```
src/main.c
Makefile
.gitignore
tests/cli.sh
README.md
```

`.gitignore` ignores `bin/`, `.stage/`, and `.worktrees/`.

```
make          # clang -std=c11 -Wall -Wextra -Werror
              # -framework IOKit -framework CoreFoundation
              # → bin/capslock
make test     # argv contract against the real binary
make install  # PREFIX=/usr/local (overrideable)
make clean
```

`tests/cli.sh` is a black-box runner for unknown/extra args. It does not mock IOKit.

## Verification

No mocked IOKit.

Argv (automated):

- Bad args print `usage: capslock [on|off|status]` to stderr and exit 1 (`make test`)

Lock state (real binary on this Mac):

1. `./bin/capslock status` prints `on` or `off`
2. `./bin/capslock` flips that value
3. Typed letters follow the new lock while Karabiner still remaps the Caps Lock key
4. `./bin/capslock on` and `off` are idempotent
