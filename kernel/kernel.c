#include "aspace.h"
#include "cluster.h"
#include "bootinfo_api.h"
#include "console.h"
#include "fs.h"
#include "gdt.h"
#include "interrupts.h"
#include "keyboard.h"
#include "kernel.h"
#include "memory.h"
#include "mouse.h"
#include "netfs.h"
#include "power.h"
#include "pit.h"
#include "sched.h"
#include "shell.h"
#include "smp.h"
#include "serial.h"
#include "syscall.h"
#include "trace.h"
#include "usermode.h"
#include "vfs.h"

void kernel_panic(const char *message) {
    console_printf("PANIC: %s\n", message);
    serial_printf("PANIC: %s\n", message);
    for (;;) {
        __asm__ volatile("hlt");
    }
}

void kernel_main(struct boot_info *boot_info) {
    console_init();
    serial_init();
    console_clear();
    console_boot_begin();
    bootinfo_set(boot_info);
    memory_init(boot_info);
    aspace_init();
    console_boot_progress(3);
    gdt_init();
    console_boot_progress(4);
    keyboard_init();
    mouse_init();
    power_init();
    smp_init();
    interrupts_init();
    console_boot_progress(5);
    sched_init();
    trace_init();
    console_boot_progress(6);
    netfs_init();
    vfs_init();
    syscall_init();
    usermode_init();
    fs_init();
    cluster_init();
    console_boot_progress(7);
    interrupts_enable();
    console_boot_progress(8);
    console_boot_finish();
    {
        u64 boot_screen_until = pit_ticks() + 50;
        while (pit_ticks() < boot_screen_until) {
            __asm__ volatile("hlt");
        }
    }

    console_write("BB kernel booted\n");
    serial_write("BB kernel booted\n");
    console_printf("memory=%lu bytes regions=%lu\n", memory_total_bytes(), memory_region_count());
    serial_printf("memory=%lu bytes regions=%lu\n", memory_total_bytes(), memory_region_count());

    shell_run();
}
