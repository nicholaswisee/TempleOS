<p align="center">
  <img src="TempleOS_logo.png" />
</p>

# TempleOS — IF2130 Operating Systems Version

>A 32-bit Operating System for the IF2130 Operating Systems course. Boots with GRUB, runs in QEMU, and features according to specifications.

## Contributors
- Samuelson Dharmawan Tanuraharja (13524001)
- Aufa Rienaldifaza Ahmad (13524027)
- Nicholas Wise Saragih Sumbayak (13524037)
- Narendra Dharma Wistara M (13524044)


## Specifications

This repository contains a small x86 32-bit protected mode operating system kernel and boot image. Releases correspond to the following milestones:

- Milestone 0 (v0.0.0): Toolchain, Kernel, GDT
- Milestone 1 (v0.1.0): Frambuffer, Interrupt, Keyboard Driver
- Milestone 2 (v0.2.x): EXT2 File System **(TBD)**
- Milestone 3 (v0.3.x): Paging, User Mode, Shell **(TBD)**
- Milestone 4 (v1.0.x): Process, Scheduler, Multitasking, Env **(TBD)**


## How to Run

### Requirements

This project is meant to be run on Linux. To start, install the necessary packages through the script below.

```bash
sudo apt update
sudo apt install -y nasm gcc qemu-system-x86 make genisoimage gdb
```

For Apple Silicon (M series models), follow the guide [here](https://docs.google.com/document/d/1kexL8QslJY86gHtmFAPOCOb9EWp8Xzt5EI_-cwZpZsc/edit?tab=t.0#heading=h.mdl18ntcayin).


### Build and Run

To run the project using the given **makefile**, execute the scripts below:

```bash
# From the repo root
make clean      
make run
```

You may also start the OS using **VSCode**'s native debugger (the shortcut being F5).
