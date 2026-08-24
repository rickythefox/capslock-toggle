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
