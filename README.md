# Simple Virtual Character Device Driver

A Linux kernel module that creates a virtual character device, `/dev/vchardev`, backed by a buffer in kernel memory. A user-space program talks to it with the ordinary `open()`, `read()`, `write()` and `close()` system calls, and every operation is logged to the kernel log so you can watch it happen.

**Operating Systems (1BCS304) · CCA · Project 28 · Simple Virtual Character Device Driver**
BMS Institute of Technology and Management, Department of CSE, 2026-27
Guide: Dr. Vinutha K, Associate Professor

No hardware is needed. The whole project runs on any Ubuntu machine or virtual machine, so you can follow this guide from a blank Windows laptop. Tested on Ubuntu Server 24.04.5 LTS (kernel 6.8.0-151-generic, gcc 13.3.0) inside VirtualBox on Windows.

## Contents

1. [Team](#team)
2. [What this project shows](#what-this-project-shows)
3. [Quick start](#quick-start)
4. [Step 1: Get an Ubuntu machine](#step-1-get-an-ubuntu-machine)
5. [Step 2: Log in and check the internet](#step-2-log-in-and-check-the-internet)
6. [Step 3: Install the build tools](#step-3-install-the-build-tools)
7. [Step 4: Get the code](#step-4-get-the-code)
8. [Step 5: Build the driver](#step-5-build-the-driver)
9. [Step 6: Load it and test it](#step-6-load-it-and-test-it)
10. [Step 7: Unload the driver](#step-7-unload-the-driver)
11. [Experiments](#experiments)
12. [How it works](#how-it-works)
13. [Code walkthrough](#code-walkthrough)
14. [Troubleshooting](#troubleshooting)
15. [Repository structure](#repository-structure)
16. [Key concepts](#key-concepts)
17. [Limitations and future scope](#limitations-and-future-scope)
18. [References](#references)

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

## Quick start

Already on Ubuntu 24.04 with internet? Run these six lines. If you are starting from a blank laptop, read Step 1 first.

```
sudo apt install -y build-essential linux-headers-$(uname -r) git
git clone https://github.com/ranipatil26/vchardev-os-cca.git
cd vchardev-os-cca
make
sudo insmod vchardev.ko
sudo ./test_app
```

Type some text when it asks, then unload with `sudo rmmod vchardev`.

## Step 1: Get an Ubuntu machine

A kernel module must be built and loaded on Linux. Pick one:

- **You already have Ubuntu** (dual boot or a lab computer): skip to Step 2.
- **You have Windows:** use a virtual machine in VirtualBox. Do the following while you are online.

1. Install **Oracle VirtualBox** from virtualbox.org (choose "Windows hosts") and keep the default options.
2. Download an **Ubuntu 24.04 LTS** ISO from ubuntu.com/download. We used the *Server* ISO because it is smaller. It has no desktop, only a text screen, and you cannot paste into it. The *Desktop* ISO is about 6 GB but has a normal screen, a mouse and copy and paste. Either one works for this project.
3. In VirtualBox click **New** and fill in:
   - Name: `ubuntu`, and select the ISO you downloaded
   - Base memory: **4096 MB**
   - Processors: **2**
   - Hard disk: **25 GB**
   - Leave **Use EFI** unticked
4. If a screen asks for a user name and password (unattended install), choose a simple pair and remember it. We used the user name `student`.
5. Click **Finish**, then **Start**. The first boot and installation take about 10 to 20 minutes. Do not close the window. The machine restarts by itself and ends at a `login:` prompt.

If the screen freezes on `Loading essential drivers` or you get a crash, see [Troubleshooting](#troubleshooting).

## Step 2: Log in and check the internet

At the `ubuntu login:` prompt type your user name and press Enter, then type your password and press Enter. Nothing shows while you type the password, and that is normal. You should land on a prompt like this:

```
student@ubuntu:~$
```

Check that the machine can reach the internet:

```
sudo apt update
```

It should end with `Reading package lists... Done`. A line such as `35 packages can be upgraded` is fine, you can ignore it.

## Step 3: Install the build tools

```
sudo apt install -y build-essential linux-headers-$(uname -r) git
```

This is a small download (a few hundred MB), so it works on slow internet but can take a while. Check that it worked:

```
gcc --version
ls /lib/modules/$(uname -r)/build
```

The first command should print a gcc version. The second should list folders such as `arch`, `drivers`, `include` and `kernel`. Those are the kernel headers needed to compile a module. (In `ls`, the second character is the letter L, not the number one.)

## Step 4: Get the code

The simplest way is to clone this repository inside the Ubuntu machine:

```
git clone https://github.com/ranipatil26/vchardev-os-cca.git
cd vchardev-os-cca
ls
```

You should see `Makefile`, `README.md`, `test_app.c` and `vchardev.c`.

<details>
<summary>Other ways to get the files into the machine</summary>

**Copy from Windows with scp (works when you cannot paste into the VM):**

1. In the VM: `sudo apt install -y openssh-server`
2. Shut the VM down. In VirtualBox open **Settings → Network → Adapter 1 → Advanced → Port Forwarding** and add a rule: Name `ssh`, Protocol `TCP`, Host IP `127.0.0.1`, Host Port `2222`, Guest Port `22`. Start the VM again.
3. In Windows PowerShell, go to the folder that holds the files and run:

```
scp -P 2222 vchardev.c test_app.c Makefile student@127.0.0.1:~/
```

Type `yes` if it asks about the connection, then enter your password.

**Download from the browser:** on the GitHub page click **Code → Download ZIP**, then copy the three files into the machine.
</details>

## Step 5: Build the driver

```
make
```

This builds the kernel module `vchardev.ko` and the user-space program `test_app`. The lines `warning: the compiler differs from the one used to build the kernel` and `Skipping BTF generation` are harmless.

![make clean and make output](screenshots/01-build.png)

## Step 6: Load it and test it

**1. Load the module and check the device file**

```
sudo insmod vchardev.ko
sudo dmesg | tail -3
ls -l /dev/vchardev
```

You should see `vchardev: loaded, major=240 minor=0, buffer=1024 bytes` and a line starting with `crw-------` (the leading `c` means character device).

**2. Test with the shell**

```
echo "hello kernel" | sudo tee /dev/vchardev > /dev/null
sudo cat /dev/vchardev
```

The text you wrote comes back, read from the kernel buffer.

![insmod, ls -l and echo/cat test](screenshots/02-load-and-shell-test.png)

**3. Test with the C program**

```
sudo ./test_app
```

It prints `Enter text to write:`. Only now, type some text such as `hello from user space` and press Enter. Typing it at the normal prompt instead makes Linux treat it as a command. Then read the kernel log:

```
sudo dmesg | tail -8
```

![test_app output and dmesg log](screenshots/03-test-app-and-kernel-log.png)

**What you should see**

| Step | Command | Expected result |
|---|---|---|
| Build | `make` | `vchardev.ko` and `test_app` are created |
| Load | `sudo insmod vchardev.ko` | Log: `vchardev: loaded, major=240 minor=0, buffer=1024 bytes` |
| Device file | `ls -l /dev/vchardev` | `crw------- 1 root root 240, 0 ... /dev/vchardev` |
| Shell test | `echo ... \| sudo tee /dev/vchardev`, then `sudo cat /dev/vchardev` | The same text comes back |
| Test app | `sudo ./test_app` | `Wrote 22 bytes` and `Read 22 bytes: hello from user space` for our input (the byte count is the length of what you type) |
| Kernel log | `sudo dmesg \| tail -8` | `open() called`, `wrote 22 bytes`, `read 22 bytes`, `release() called` |
| Unload | `sudo rmmod vchardev` | Log: `vchardev: unloaded` |

## Step 7: Unload the driver

```
sudo rmmod vchardev
sudo dmesg | tail -3
```

The last line should say `vchardev: unloaded`. To delete the build files, run `make clean`.

## Experiments

### 1. Change the buffer size

Unload the module first (`sudo rmmod vchardev`), then load it with a small buffer:

```
sudo insmod vchardev.ko buffer_size=16
sudo ./test_app
sudo dmesg | tail -8
sudo rmmod vchardev
```

Type `this text is longer than sixteen bytes` (38 bytes with the newline) when `test_app` asks for text.

| `buffer_size` | Kernel log | Output |
|---|---|---|
| 1024 (default) | `loaded, ... buffer=1024 bytes` | Full text returned |
| 16 | `buffer=16 bytes`, `write truncated (38 > 16)`, `wrote 16 bytes` | `Read 16 bytes: this text is lon` |

![buffer_size=16 experiment and rmmod](screenshots/04-buffer-size-experiment.png)

### 2. Partial writes with `tee`

With the 16-byte buffer, writing the same sentence with `tee` and reading it back printed only ` bytes`. The kernel log explains why: `tee` wrote 39 bytes, the driver accepted 16, so `tee` retried with the remaining 23 (accepted 16 again) and then with the last 7. Every write replaces the buffer, so only the last 7 bytes were left.

Lesson: when a driver returns a short write count, user programs retry, and the driver's write logic (replace or append, use of the file offset) decides what the final content is.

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

The code handles the `class_create()` change in kernel 6.4, so it builds on older and newer kernels.

## Troubleshooting

| What you see | What to do |
|---|---|
| The virtual machine freezes on `Loading essential drivers`, or shows `rcu` stall messages | In Windows open **Turn Windows features on or off**, untick **Hyper-V**, **Virtual Machine Platform** and **Windows Hypervisor Platform**, and restart the laptop. In VirtualBox open **Settings → System → Acceleration** (the VM must be powered off) and set **Paravirtualization Interface** to **Default** or **None**. |
| VirtualBox Settings are greyed out | The VM is still running. Power it off completely first. |
| `ls: command not found` or `1s: command not found` | You typed the number one. Type the letter L: `ls`. |
| `insmod: ERROR: could not insert module ... File exists` | The module is already loaded. Run `sudo rmmod vchardev`, then load it again. |
| `make: *** missing separator` | Makefile command lines must start with a real Tab, not spaces. |
| `warning: the compiler differs ...` or `Skipping BTF generation` | Harmless. The module still builds. |
| `/lib/modules/.../build: No such file or directory` | Install the headers: `sudo apt install linux-headers-$(uname -r)` |
| `Permission denied` on `/dev/vchardev` | The device is root-only. Use `sudo`. |
| `/dev/vchardev` does not exist | Check `sudo dmesg \| tail` for an error from `insmod`. |
| `Operation not permitted` on `insmod` | Use `sudo`. Secure Boot can also block unsigned modules. |
| `hello: command not found` | You typed your test text at the normal prompt. Run `sudo ./test_app` first and type the text when it asks. |
| `scp` says `Connection closed` | The SSH server is not installed in the VM. Run `sudo apt install -y openssh-server` and try again. |
| `Unit ssh.service not found` | Same cause: install `openssh-server`. |
| `sudo systemctl status ssh` says `inactive (dead)` | Normal on Ubuntu 24.04. SSH starts when the first connection arrives. Run `sudo systemctl start ssh` if you want it running now. |
| Downloads are very slow | The Ubuntu ISO is the only big download. The build tools are a few hundred MB. Let `apt` finish and do not interrupt it. |
| `The VM folder contains files that were used for unattended installation` | VirtualBox is offering to remove leftover installer files. Click **Delete**. It is safe. |

## Repository structure

```
.
├── vchardev.c        The kernel module (the driver)
├── test_app.c        User-space program that writes to and reads from the device
├── Makefile          Builds the module and the test program
├── screenshots/      Evidence of the build, tests and experiment
├── LICENSE           GNU General Public License v2.0
├── .gitignore        Keeps build output out of the repository
└── README.md         This guide
```

## Key concepts

- **Character device:** a device that moves data as an ordered stream of bytes.
- **Major and minor number:** the major number identifies the driver, the minor number identifies the device instance.
- **Loadable kernel module (.ko):** kernel code that can be added and removed while the system is running.
- **User space and kernel space:** separate memory regions. User pointers cannot be trusted inside the kernel, so data is moved with `copy_to_user()` and `copy_from_user()`.
- **`dmesg`:** shows the kernel log, where the driver's `pr_info` and `pr_warn` messages go.
- **udev:** creates the device file in `/dev` when the driver registers its device.
- **Module parameter:** a value given at load time (`buffer_size=16`) that changes how the module behaves.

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
