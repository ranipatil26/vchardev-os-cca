# Simple Virtual Character Device Driver

A Linux kernel module that creates a virtual character device, `/dev/vchardev`, backed by a buffer in kernel memory. A user-space program talks to it with the ordinary `open()`, `read()`, `write()` and `close()` system calls, and every operation is logged to the kernel log so you can watch it happen.

**Operating Systems (1BCS304) · CCA · Project 28**
BMS Institute of Technology and Management, Department of CSE, 2026-27
Guide: Dr. Vinutha K, Associate Professor

## Team

| Member | USN | Part of the project |
|---|---|---|
| Rani Gavadu Patil | 1TE25CS224 | Module init and cleanup, device registration |
| Rahul Raj | 1BY25CS243 | File operations: open, read, write, release |
| Gaurang Kumar | 1BY25CS110 | Test application, Makefile, build and load/unload testing |
| Rachit Arora | 1BY25CS238 | Experiments, `dmesg` analysis, report and GitHub upload |

## What this project shows

- How a loadable kernel module is built, loaded and unloaded.
- How a driver registers a device number and creates a device file.
- How a user program reaches a driver through system calls.
- How data crosses the user-space / kernel-space boundary safely.
- How a module parameter (`buffer_size`) changes the driver's behaviour at load time.

## Demo

**1. Build the module and the test program**

![make clean and make output](screenshots/01-build.jpg)

**2. Load the module, check the device file, test with echo and cat**

![insmod, ls -l and echo/cat test](screenshots/02-load-and-shell-test.jpg)

**3. Run the test application and read the kernel log**

![test_app output and dmesg log](screenshots/03-test-app-and-kernel-log.jpg)

**4. Experiment: load with a 16-byte buffer, then unload**

![buffer_size=16 experiment and rmmod](screenshots/04-buffer-size-experiment.jpg)

## How it works

```mermaid
flowchart LR
    A["test_app, cat, echo"] -->|"open, read, write, close"| B["/dev/vchardev"]
    B -->|"major 240, minor 0"| C["VFS and file_operations table"]
    C --> D["vchardev.ko (the driver)"]
    D <-->|"copy_to_user, copy_from_user"| E[("Kernel buffer")]
    D -->|"pr_info, pr_warn"| F["Kernel log (dmesg)"]
```

One write and one read, step by step:

```mermaid
sequenceDiagram
    participant U as test_app (user space)
    participant K as Kernel (VFS)
    participant D as vchardev driver
    U->>K: open("/dev/vchardev")
    K->>D: vchar_open()
    D-->>U: file descriptor
    U->>K: write(fd, text)
    K->>D: vchar_write()
    D->>D: copy_from_user() into kernel buffer
    D-->>U: bytes written
    U->>K: lseek(fd, 0) then read(fd)
    K->>D: vchar_read()
    D->>D: copy_to_user() from kernel buffer
    D-->>U: bytes read
    U->>K: close(fd)
    K->>D: vchar_release()
```

Life of the module:

```mermaid
flowchart TD
    A["sudo insmod vchardev.ko"] --> B["vchar_init()"]
    B --> C["kzalloc: allocate the buffer"]
    C --> D["alloc_chrdev_region: get major and minor"]
    D --> E["cdev_add: link device to file_operations"]
    E --> F["class_create and device_create"]
    F --> G["udev creates /dev/vchardev"]
    G --> H["sudo rmmod vchardev"]
    H --> I["vchar_exit(): undo everything in reverse order"]
```

## Repository structure

```
.
├── vchardev.c        The kernel module (the driver)
├── test_app.c        User-space program that writes to and reads from the device
├── Makefile          Builds the module and the test program
├── screenshots/      Evidence of the build, tests and experiment
├── .gitignore        Keeps build output out of the repository
└── README.md         This guide
```

## Requirements

- Ubuntu 24.04 LTS (tested on kernel 6.8.0-151-generic, gcc 13.3.0, inside VirtualBox)
- Build tools and kernel headers:

```
sudo apt install build-essential linux-headers-$(uname -r)
```

The code handles the `class_create()` change in kernel 6.4, so it builds on older and newer kernels.

## Build and run

```
git clone <this-repository-url>
cd <repository-folder>
make
```

Load the module and check the device file:

```
sudo insmod vchardev.ko
sudo dmesg | tail -3
ls -l /dev/vchardev
```

Write and read with the shell:

```
echo "hello kernel" | sudo tee /dev/vchardev > /dev/null
sudo cat /dev/vchardev
```

Write and read with the test program (type some text when it asks):

```
sudo ./test_app
sudo dmesg | tail -8
```

Unload:

```
sudo rmmod vchardev
sudo dmesg | tail -3
```

Clean up build files with `make clean`.

## Walkthrough: what you should see

| Step | Command | Expected result |
|---|---|---|
| Build | `make` | `vchardev.ko` and `test_app` are created |
| Load | `sudo insmod vchardev.ko` | Log: `vchardev: loaded, major=240 minor=0, buffer=1024 bytes` |
| Device file | `ls -l /dev/vchardev` | `crw------- 1 root root 240, 0 ... /dev/vchardev` (the leading `c` means character device) |
| Shell test | `echo ... \| sudo tee /dev/vchardev`, then `sudo cat /dev/vchardev` | The same text comes back from the kernel buffer |
| Test app | `sudo ./test_app` | `Wrote 22 bytes` and `Read 22 bytes: hello from user space` for that input |
| Kernel log | `sudo dmesg \| tail -8` | `open() called`, `wrote 22 bytes`, `read 22 bytes`, `release() called` |
| Unload | `sudo rmmod vchardev` | Log: `vchardev: unloaded` |

## Experiments

### 1. Change the buffer size

```
sudo insmod vchardev.ko buffer_size=16
sudo ./test_app
```

Input: `this text is longer than sixteen bytes` (38 bytes with the newline).

| `buffer_size` | Kernel log | Output |
|---|---|---|
| 1024 (default) | `loaded, ... buffer=1024 bytes` | Full text returned |
| 16 | `buffer=16 bytes`, `write truncated (38 > 16)`, `wrote 16 bytes` | `Read 16 bytes: this text is lon` |

### 2. Partial writes with `tee`

With the 16-byte buffer, writing the same sentence with `tee` and reading it back printed only ` bytes`. The kernel log explains why: `tee` wrote 39 bytes, the driver accepted 16, so `tee` retried with the remaining 23 (accepted 16 again) and then with the last 7. Every write replaces the buffer, so only the last 7 bytes were left.

Lesson: when a driver returns a short write count, user programs retry, and the driver's write logic (replace or append, use of the file offset) decides what the final content is.

## Code walkthrough

| Part | What it does |
|---|---|
| `buffer_size` parameter | Set at load time: `insmod vchardev.ko buffer_size=16` |
| `vchar_init()` | Runs on `insmod`. Allocates the buffer, gets a device number, registers the device, creates `/dev/vchardev`. Error labels undo earlier steps if a later one fails. |
| `vchar_exit()` | Runs on `rmmod`. Removes the device, class and number, then frees the buffer. |
| `file_operations` table | Connects the system calls `open`, `read`, `write` and `close` to the driver's functions |
| `vchar_open()` / `vchar_release()` | Count opens and log a message |
| `vchar_write()` | `copy_from_user()` into the buffer. Truncates at `buffer_size` and logs a warning. Each write replaces the old content. |
| `vchar_read()` | `copy_to_user()` from the buffer. Uses the file offset and returns 0 at the end, which is how `cat` knows to stop. |
| Mutex | Stops two programs from changing the buffer at the same time |
| `test_app.c` | Opens the device, writes a line, uses `lseek()` to go back to the start, reads it back and prints it |
| `Makefile` | `obj-m += vchardev.o` tells the kernel build system to make the module. A second line compiles `test_app`. |

## Troubleshooting

| What you see | What to do |
|---|---|
| `insmod: ERROR: could not insert module ... File exists` | The module is already loaded. Run `sudo rmmod vchardev`, then load it again. |
| `make: *** missing separator` | Makefile command lines must start with a real Tab, not spaces. |
| `warning: the compiler differs from the one used to build the kernel` or `Skipping BTF generation` | Harmless. The module still builds. |
| `No such file or directory: /lib/modules/.../build` | Install the headers: `sudo apt install linux-headers-$(uname -r)` |
| `Permission denied` on `/dev/vchardev` | The device is root-only. Use `sudo`. |
| `/dev/vchardev` does not exist | Check `sudo dmesg \| tail` for an error from `insmod`. |
| `Operation not permitted` on `insmod` | Use `sudo`. Secure Boot can also block unsigned modules. |

## Key concepts

- **Character device:** a device that moves data as an ordered stream of bytes.
- **Major and minor number:** the major number identifies the driver, the minor number identifies the device instance.
- **Loadable kernel module (.ko):** kernel code that can be added and removed while the system is running.
- **User space and kernel space:** separate memory regions. User pointers cannot be trusted inside the kernel, so data is moved with `copy_to_user()` and `copy_from_user()`.
- **`dmesg`:** shows the kernel log, where the driver's `pr_info` and `pr_warn` messages go.
- **udev:** creates the device file in `/dev` when the driver registers its device.

## Limitations and future scope

- One shared buffer; each write replaces the previous content.
- No `ioctl()` commands, blocking reads or `poll()` support.
- The device file is root-only.

Ideas: add `ioctl()` (set, get, reset, status), append writes that honour the file offset, several devices with separate buffers, wait queues for blocking reads, and a udev rule for non-root access.

## References

1. J. Corbet, A. Rubini and G. Kroah-Hartman, *Linux Device Drivers*, 3rd Edition, O'Reilly Media, 2005.
2. Linux kernel documentation: https://docs.kernel.org/
3. P. Salzman et al., *The Linux Kernel Module Programming Guide*.
4. Linux manual pages: `insmod(8)`, `rmmod(8)`, `dmesg(1)`, `open(2)`, `read(2)`, `write(2)`.
