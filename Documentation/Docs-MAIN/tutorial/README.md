# BumbelBee Tutorial

This is a guided read through the OS, starting with C and assembly and ending with the kernel's current feature boundaries. Keep the source open beside the lesson; the point is to connect each idea to code that is actually here.

Read the chapters in order:

1. [C basics](01-c-basics.md)
2. [Assembly basics](02-assembly-basics.md)
3. [How the boot path works](03-how-computers-and-this-kernel-boot.md)
4. [Kernel subsystems](04-kernel-subsystems.md)
5. [VFS, processes, networking, and POSIX](05-vfs-processes-networking-and-posix.md)
6. [Implemented and still planned](06-implemented-vs-planned.md)

After a chapter, open the files it points to and boot the OS if you can. The shell helps connect the diagrams and explanations to live output.

## A note on the current limits

BB has real boot code, interrupts, a scheduler, trace storage, a VFS, an ELF loader for the ring3 demo, and a VirtIO-based two-guest experiment. It does not yet provide a full POSIX userland, general per-process address spaces, arbitrary workload replay, or a production distributed system. The final chapter separates the working demo paths from those larger pieces.
