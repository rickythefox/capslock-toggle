# Caps Lock Toggle Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Ship a `capslock` CLI that reads and writes the HID Caps Lock lock state so Karabiner's Caps Lock remap is ignored.

**Architecture:** One C file talks to `IOHIDSystem` via `IOHIDGetModifierLockState` / `IOHIDSetModifierLockState`. No key events. Makefile builds `bin/capslock`. A shell script covers argv failures; live lock-state checks run on this Mac.

**Tech Stack:** C11, clang, IOKit, CoreFoundation, make.

**Spec:** `docs/superpowers/specs/2026-08-24-capslock-toggle-design.md`

## Global Constraints

- Binary name is `capslock`.
- Args are the exact strings `on`, `off`, or `status`. At most one argument. No flags.
- No args means toggle.
- Stdout on success is exactly `on` or `off` plus a newline.
- Usage on stderr is exactly `usage: capslock [on|off|status]`.
- IOHIDSystem open failure stderr is exactly `failed to open IOHIDSystem`.
- Get/set failure stderr is exactly `failed to get/set caps lock`.
- Exit 0 on success, exit 1 on any failure. No retries, no fallbacks.
- Single production translation unit: `src/main.c`.
- `kIOMainPortDefault`, not `kIOMasterPortDefault`.
- Do not post key events (`CGEvent`, AppleScript, `hidutil`).
- Comment above every block in C.
- macOS only.

## File Structure

- Create: `src/main.c` — argv parse, IOHIDSystem connect, get/set lock, print state.
- Create: `Makefile` — `all`, `test`, `install`, `clean`.
- Create: `.gitignore` — ignore `bin/`.
- Create: `tests/cli.sh` — argv contract against the built binary.

---

### Task 1: CLI binary and argv contract

**Files:**
- Create: `src/main.c`
- Create: `Makefile`
- Create: `.gitignore`
- Create: `tests/cli.sh`

**Interfaces:**
- Consumes: IOKit `IOHIDGetModifierLockState` / `IOHIDSetModifierLockState` on `IOHIDSystem` with `kIOHIDCapsLockState`.
- Produces: `bin/capslock` with commands toggle / `on` / `off` / `status`.

- [ ] **Step 1: Write the failing argv tests**

Create `tests/cli.sh`:

```sh
#!/bin/sh
set -eu

BIN=./bin/capslock

fail() {
    printf 'FAIL: %s\n' "$*" >&2
    exit 1
}

check_usage() {
    rc=0
    err=$("$BIN" "$@" 2>&1 >/dev/null) || rc=$?
    if [ "$rc" -ne 1 ]; then
        fail "expected exit 1 from: $BIN $*"
    fi
    if [ "$err" != "usage: capslock [on|off|status]" ]; then
        fail "bad usage from: $BIN $* (got: $err)"
    fi
}

if [ ! -x "$BIN" ]; then
    fail "missing $BIN"
fi

check_usage foo
check_usage on off
check_usage --help
check_usage ON
check_usage status extra

printf 'ok\n'
```

`2>&1 >/dev/null` captures stderr into `err` and discards stdout.

- [ ] **Step 2: Run tests to verify they fail**

Run: `sh tests/cli.sh`

Expected: FAIL with `missing ./bin/capslock`

- [ ] **Step 3: Write Makefile, gitignore, and main.c**

Create `.gitignore`:

```
/bin/
/.stage/
```

Create `Makefile`:

```makefile
CC = clang
CFLAGS = -std=c11 -Wall -Wextra -Werror
LIBS = -framework IOKit -framework CoreFoundation
PREFIX ?= /usr/local

.PHONY: all clean install test

all: bin/capslock

bin/capslock: src/main.c
	mkdir -p bin
	$(CC) $(CFLAGS) -o $@ $< $(LIBS)

clean:
	rm -rf bin

install: bin/capslock
	install -d $(PREFIX)/bin
	install -m 755 bin/capslock $(PREFIX)/bin/capslock

test: bin/capslock
	sh tests/cli.sh
```

Create `src/main.c`:

```c
#include <IOKit/IOKitLib.h>
#include <IOKit/hidsystem/IOHIDLib.h>
#include <IOKit/hidsystem/IOHIDParameter.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

typedef enum {
    CMD_TOGGLE,
    CMD_ON,
    CMD_OFF,
    CMD_STATUS,
    CMD_USAGE
} command_t;

static void usage(void) {
    fprintf(stderr, "usage: capslock [on|off|status]\n");
}

static command_t parse_command(int argc, char **argv) {
    /* No argument means toggle. */
    if (argc == 1) {
        return CMD_TOGGLE;
    }

    /* Anything other than exactly one argument is usage. */
    if (argc != 2) {
        return CMD_USAGE;
    }

    /* Match only the exact lowercase command strings. */
    if (strcmp(argv[1], "on") == 0) {
        return CMD_ON;
    }
    if (strcmp(argv[1], "off") == 0) {
        return CMD_OFF;
    }
    if (strcmp(argv[1], "status") == 0) {
        return CMD_STATUS;
    }
    return CMD_USAGE;
}

static int open_hid(io_connect_t *connect) {
    /* Look up the HID system service. */
    io_service_t service = IOServiceGetMatchingService(
        kIOMainPortDefault,
        IOServiceMatching(kIOHIDSystemClass));
    if (service == IO_OBJECT_NULL) {
        fprintf(stderr, "failed to open IOHIDSystem\n");
        return -1;
    }

    /* Open a parameter connection; release the service either way. */
    kern_return_t kr = IOServiceOpen(
        service,
        mach_task_self(),
        kIOHIDParamConnectType,
        connect);
    IOObjectRelease(service);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "failed to open IOHIDSystem\n");
        return -1;
    }
    return 0;
}

static int get_caps(io_connect_t connect, bool *state) {
    /* IOHIDGetModifierLockState writes the current lock into value. */
    bool value = false;
    kern_return_t kr = IOHIDGetModifierLockState(
        connect,
        kIOHIDCapsLockState,
        &value);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "failed to get/set caps lock\n");
        return -1;
    }
    *state = value;
    return 0;
}

static int set_caps(io_connect_t connect, bool state) {
    /* Set the HID lock state, not a key event. */
    kern_return_t kr = IOHIDSetModifierLockState(
        connect,
        kIOHIDCapsLockState,
        state);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "failed to get/set caps lock\n");
        return -1;
    }
    return 0;
}

static void print_state(bool state) {
    puts(state ? "on" : "off");
}

int main(int argc, char **argv) {
    /* Reject unknown or extra arguments before touching IOKit. */
    command_t cmd = parse_command(argc, argv);
    if (cmd == CMD_USAGE) {
        usage();
        return 1;
    }

    io_connect_t connect = IO_OBJECT_NULL;
    if (open_hid(&connect) != 0) {
        return 1;
    }

    bool state = false;

    /* status is read-only. */
    if (cmd == CMD_STATUS) {
        if (get_caps(connect, &state) != 0) {
            IOServiceClose(connect);
            return 1;
        }
        print_state(state);
        IOServiceClose(connect);
        return 0;
    }

    /* on/off set an explicit value; toggle flips the current lock. */
    bool desired = false;
    if (cmd == CMD_ON) {
        desired = true;
    } else if (cmd == CMD_OFF) {
        desired = false;
    } else if (get_caps(connect, &state) != 0) {
        IOServiceClose(connect);
        return 1;
    } else {
        desired = !state;
    }

    if (set_caps(connect, desired) != 0) {
        IOServiceClose(connect);
        return 1;
    }
    print_state(desired);
    IOServiceClose(connect);
    return 0;
}
```

If `IOHIDGetModifierLockState` wants `boolean_t *` instead of `bool *`, change `get_caps` to use `boolean_t value` and assign `*state = value`. Do not add a fallback path.

- [ ] **Step 4: Build, run argv tests, and check install staging**

Run: `make test`

Expected: compile with no warnings, then `ok`.

Run:

```sh
make install PREFIX="$PWD/.stage"
test -x .stage/bin/capslock
rm -rf .stage
```

Expected: `.stage/bin/capslock` exists and is executable.

- [ ] **Step 5: Commit**

```bash
git add src/main.c Makefile .gitignore tests/cli.sh
git commit -m "Add capslock CLI with IOKit lock-state control."
```

---

### Task 2: Live lock-state verification

**Files:**
- Modify: `src/main.c` only if a live check fails
- Test: run `./bin/capslock` on this Mac

**Interfaces:**
- Consumes: `bin/capslock` from Task 1.
- Produces: confirmed lock-state behavior while Karabiner still remaps the Caps Lock key.

- [ ] **Step 1: Read current state**

Run: `./bin/capslock status`

Expected: one line, `on` or `off`, exit 0. Save this value as `BEFORE`.

- [ ] **Step 2: Toggle and confirm flip**

Run: `./bin/capslock`

Expected: the opposite of `BEFORE`, exit 0.

Run: `./bin/capslock status`

Expected: same as the toggle output.

- [ ] **Step 3: Confirm typing follows the lock**

With lock `on`, type `abc` in a text field. Expected: `ABC`.

The physical Caps Lock key must still be Hyper / Escape / Ctrl-B, not a lock toggle.

- [ ] **Step 4: Confirm on/off are idempotent**

Run:

```sh
./bin/capslock off
./bin/capslock off
./bin/capslock on
./bin/capslock on
./bin/capslock off
```

Expected stdout:

```
off
off
on
on
off
```

Each command exit 0.

- [ ] **Step 5: Restore the original state**

If `BEFORE` was `on`, run `./bin/capslock on`. Otherwise run `./bin/capslock off`.

Expected: prints `BEFORE`, exit 0.

- [ ] **Step 6: Commit only if source changed**

If `src/main.c` changed to fix a live failure:

```bash
git add src/main.c
git commit -m "Fix capslock IOKit lock-state handling."
```

If nothing changed, do not create an empty commit.
