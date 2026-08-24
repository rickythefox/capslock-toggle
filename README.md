# capslock

Toggle the macOS Caps Lock lock state from the command line.

Sets the HID modifier lock through IOKit. It does not post a Caps Lock key event, so Karabiner remaps of that key are ignored.

## Usage

```
capslock           toggle, print new state
capslock on        set on
capslock off       set off
capslock status    print current state
```

Success prints `on` or `off`.

## Build

```
make
make test
make install          # PREFIX=/usr/local
```

macOS only. Needs IOKit.
