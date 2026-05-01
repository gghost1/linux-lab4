# Lab 4: Kernel Modules

## Antipov Dmitrii, repo: https://github.com/gghost1/linux-lab4 (source code)

## Goal

The goal was to implement a Linux character device kernel module named `int_stack.ko`.
The device stores a stack of integers and supports:

- `write()` as `push`
- `read()` as `pop`
- `ioctl()` as stack size configuration
- a userspace utility named `kernel_stack`

The implementation was developed locally and built/tested on a remote Linux server.

## Environment

Remote server:

```text
Linux fhmklrpg0dge0486aglf 5.15.0-176-generic #186-Ubuntu SMP Fri Mar 13 11:01:42 UTC 2026 x86_64 x86_64 x86_64 GNU/Linux
Distributor ID: Ubuntu
Description:    Ubuntu 22.04.5 LTS
Release:        22.04
Codename:       jammy
```

Kernel headers, `make`, and `gcc` present on the server.

## Files

- [`int_stack.c`](https://github.com/gghost1/linux-lab4/blob/main/int_stack.c) - kernel module implementation.
- [`int_stack.h`](https://github.com/gghost1/linux-lab4/blob/main/int_stack.h) - shared device name and ioctl constants.
- [`kernel_stack.c`](https://github.com/gghost1/linux-lab4/blob/main/kernel_stack.c) - userspace CLI.
- [`Makefile`](https://github.com/gghost1/linux-lab4/blob/main/Makefile) - builds both the kernel module and the CLI.

## Kernel Module Design

The module registers one character device:

```text
/dev/int_stack
```

The device is created with:

- `alloc_chrdev_region()`
- `cdev_add()`
- `class_create()`
- `device_create()`

The device node mode is set to `0666`, so the CLI can use it without `sudo`.

The stack is module-global. This is required because every CLI command opens the device in a new process:

```text
./kernel_stack push 1
./kernel_stack pop
```

If the stack were stored per opened file descriptor, the value pushed by one command would disappear when that process exited.

## Stack Algorithm

The stack uses a dynamically allocated integer array:

```c
static int *stack_data;
static size_t stack_size;
static size_t stack_capacity;
```

Push:

1. Copy one integer from userspace.
2. Lock the stack.
3. Check `stack_size == stack_capacity`.
4. If full, return `-ERANGE`.
5. Store the value at `stack_data[stack_size]`.
6. Increment `stack_size`.

Pop:

1. Lock the stack.
2. If `stack_size == 0`, return `0` bytes.
3. Read `stack_data[stack_size - 1]`.
4. Copy the value to userspace.
5. Decrement `stack_size`.

Returning `0` bytes on empty stack lets the CLI print:

```text
NULL
```

Resize:

1. `ioctl()` receives the new maximum size.
2. Values `<= 0` are rejected with `-EINVAL`.
3. A new array is allocated with `kmalloc_array()`.
4. The old array is freed with `kfree()`.
5. The stack is reset to empty.

Resetting the stack on resize was chosen because it gives deterministic behavior and avoids silently truncating old values when the new size is smaller.

## Synchronization

The module uses:

```c
static DECLARE_RWSEM(stack_sem);
```

All operations that change stack state take the write side of the semaphore:

- `write()` changes `stack_size`
- `read()` also changes `stack_size` because pop is destructive
- `ioctl()` replaces the array and resets metadata

This solves the readers-writers problem for this API: all mutating accesses are serialized, so concurrent users cannot corrupt `stack_data`, `stack_size`, or `stack_capacity`.

## Error Handling

Implemented error cases:

- Pop from empty stack: kernel returns `0` bytes, CLI prints `NULL`.
- Push to full stack: kernel returns `-ERANGE`.
- Invalid size in CLI: prints `ERROR: size should be > 0`.
- Invalid `ioctl` size in kernel: returns `-EINVAL`.
- Bad userspace pointer: returns `-EFAULT`.
- Unknown ioctl command: returns `-ENOTTY`.

Important note: Linux processes return exit statuses as unsigned 8-bit values in the shell.
The CLI returns `-errno`, so `-ERANGE` is `-34`, but `$?` displays `222` because `256 - 34 = 222`.
The kernel errno itself was verified separately as `ERANGE`.

## Build

![](./screenshots/build.png)

## Load Device

![](./screenshots/load-device.png)

## Functional Tests

### Push, Full Stack, Pop, Empty Stack

![](./screenshots/test.png)

The logical errno is `-34` (`-ERANGE`).
The shell displays it as `222`.

### Unwind

![](./screenshots/test-unwind.png)

This proves LIFO order.

### Invalid Sizes

![](./screenshots/test-invalid-size.png)

`234` is shell representation of `-EINVAL` because `256 - 22 = 234`.

### ERANGE Check

![](./screenshots/test-erange.png)

This verifies that the kernel module returns `ERANGE` when writing to a full stack.

## Cleanup

![](./screenshots/cleanup.png)
