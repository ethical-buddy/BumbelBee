#include "manual.h"

#include "string.h"

struct manual_page {
    const char *topic;
    const char *body;
};

static const char *all_commands =
    "help\n"
    "man\n"
    "ls\n"
    "cat\n"
    "write\n"
    "open\n"
    "readfd\n"
    "writefd\n"
    "close\n"
    "fork\n"
    "execve\n"
    "run\n"
    "waitpid\n"
    "ping\n"
    "ps\n"
    "netstat\n"
    "mouse status\n"
    "power status\n"
    "power perf\n"
    "power balanced\n"
    "power saver\n"
    "power bench\n"
    "sim\n"
    "net send\n"
    "net inject\n"
    "net loopback\n"
    "net fault status\n"
    "net fault drop-every\n"
    "net fault clear\n"
    "cluster status\n"
    "cluster run primes\n"
    "cluster put\n"
    "cluster get\n"
    "cluster objects\n"
    "clear\n"
    "gui on\n"
    "gui off\n"
    "uname\n"
    "uptime\n"
    "fsinfo\n"
    "state\n"
    "smpinfo\n"
    "explain\n"
    "posix status\n"
    "perf\n"
    "demo record\n"
    "demo replay\n"
    "trace start\n"
    "trace stop\n"
    "trace list\n"
    "trace export\n"
    "trace stats\n"
    "traceview\n"
    "replay session\n"
    "meminfo\n"
    "irqstat\n"
    "attack_sim\n"
    "sysload\n"
    "lifecycle_test\n"
    "proc\n";

static const struct manual_page pages[] = {
    {"help",
     "NAME\n"
     "  help - show the command surface in one line\n\n"
     "USAGE\n"
     "  help\n\n"
     "DESCRIPTION\n"
     "  Prints all commands one per line. Use 'man <command>' for a full manual page.\n"},
    {"man",
     "NAME\n"
     "  man - print a built-in manual page\n\n"
     "USAGE\n"
      "  man <topic>\n\n"
     "TOPICS\n"
     "  commands, help, ls, cat, write, open, readfd, writefd, close, fork, execve, run, waitpid,\n"
     "  ping, ps, netstat, mouse, power, sim, cluster, gui, trace, demo, proc, posix, perf\n"},
    {"commands",
     "COMMANDS\n"
     "  help\n"
     "  man\n"
     "  ls\n"
     "  cat\n"
     "  write\n"
     "  open\n"
     "  readfd\n"
     "  writefd\n"
     "  close\n"
     "  fork\n"
     "  execve\n"
     "  run\n"
     "  waitpid\n"
     "  ping\n"
     "  ps\n"
     "  netstat\n"
     "  mouse status\n"
     "  power status\n"
     "  power perf\n"
     "  power balanced\n"
     "  power saver\n"
     "  power bench\n"
     "  sim\n"
     "  net send\n"
     "  net inject\n"
     "  net loopback\n"
    "  net fault status\n"
    "  net fault drop-every\n"
    "  net fault clear\n"
     "  cluster status\n"
     "  cluster run primes\n"
     "  cluster put\n"
     "  cluster get\n"
     "  cluster objects\n"
     "  clear\n"
     "  gui on\n"
     "  gui off\n"
     "  uname\n"
     "  uptime\n"
     "  fsinfo\n"
     "  state\n"
     "  smpinfo\n"
     "  explain\n"
     "  posix status\n"
     "  perf\n"
     "  demo record\n"
     "  demo replay\n"
     "  trace start\n"
     "  trace stop\n"
     "  trace list\n"
     "  trace export\n"
     "  trace stats\n"
     "  traceview\n"
     "  replay session\n"
     "  meminfo\n"
     "  irqstat\n"
     "  attack_sim\n"
     "  sysload\n"
     "  lifecycle_test\n"
     "  proc\n"},
    {"ls",
     "NAME\n"
     "  ls - list kernel namespaces and virtual directories\n\n"
     "USAGE\n"
     "  ls\n"
     "  ls /\n"
     "  ls /bin\n"
     "  ls /trace\n"
     "  ls /net\n"
     "  ls /proc\n\n"
     "DESCRIPTION\n"
     "  Lists the root VFS layout or a supported namespace. '/bin' lists file-backed executable paths.\n"
     "  '/trace' lists recorded trace sessions. '/net' lists packet files. '/proc' lists live kernel views.\n"},
    {"cat",
     "NAME\n"
     "  cat - read a VFS path through the syscall layer\n\n"
     "USAGE\n"
     "  cat <path>\n\n"
     "DESCRIPTION\n"
     "  Reads virtual files such as '/proc/tasks', '/proc/aspace', '/net/stats', '/trace/index',\n"
     "  '/bin/ping', and '/bin/ring3demo'. Useful for inspecting the kernel state without leaving the shell.\n"},
    {"write",
     "NAME\n"
     "  write - write text into a writable VFS path\n\n"
     "USAGE\n"
     "  write /net/tx <payload>\n"
     "  write /net/rx/inject <payload>\n"
     "  write /net/config/loopback <0|1>\n\n"
     "DESCRIPTION\n"
     "  Sends packets, injects receive packets, or updates simple network configuration by treating\n"
     "  those interfaces as writable files.\n"},
    {"open",
     "NAME\n"
     "  open - open a VFS path and return a file descriptor\n\n"
     "USAGE\n"
      "  open <path> <r|w|rw>\n"
     "  open /net/stats r\n\n"
     "DESCRIPTION\n"
     "  Opens a VFS path through the descriptor layer. Use 'man readfd', 'man writefd', and\n"
     "  'man close' for the rest of the descriptor workflow.\n"},
    {"readfd",
     "NAME\n"
     "  readfd - read data from an open file descriptor\n\n"
     "USAGE\n"
      "  readfd <fd>\n"
     "  readfd 0\n\n"
     "DESCRIPTION\n"
     "  Reads bytes from an open descriptor. Works with VFS-backed namespaces such as /net, /proc,\n"
     "  /trace, and /bin.\n"},
    {"writefd",
     "NAME\n"
     "  writefd - write data to an open file descriptor\n\n"
     "USAGE\n"
     "  writefd <fd> <data>\n"
     "  writefd 0 hello\n\n"
     "DESCRIPTION\n"
     "  Writes bytes to an open writable descriptor. Use with paths opened by 'open <path> w' or\n"
     "  'open <path> rw'.\n"},
    {"close",
     "NAME\n"
     "  close - close an open file descriptor\n\n"
     "USAGE\n"
     "  close <fd>\n"
     "  close 0\n\n"
     "DESCRIPTION\n"
     "  Closes a descriptor opened through the VFS layer.\n"},
    {"fork",
     "NAME\n"
     "  fork - spawn a child kernel task\n\n"
     "USAGE\n"
     "  fork\n\n"
     "DESCRIPTION\n"
     "  Creates a child task for scheduler and lifecycle testing. Current semantics are kernel-task style,\n"
     "  not full process-memory cloning.\n"},
    {"execve",
     "NAME\n"
     "  execve, run - start a built-in executable path\n\n"
     "USAGE\n"
     "  execve /bin/ping loopback 2\n"
     "  run /bin/ring3demo\n"
     "  run /bin/ps\n"
     "  run /bin/netstat\n\n"
     "DESCRIPTION\n"
     "  '/bin' paths now expose file-backed executable images. The stable user-facing paths are 'run /bin/ping',\n"
     "  'run /bin/ps', 'run /bin/netstat', and 'run /bin/ring3demo'. The deeper spawned-task exec path remains\n"
     "  a prototype ABI surface rather than a full POSIX process loader.\n"},
    {"waitpid",
     "NAME\n"
     "  waitpid - wait for a task to finish\n\n"
     "USAGE\n"
     "  waitpid <pid>\n\n"
     "DESCRIPTION\n"
     "  Waits until the chosen task reaches zombie state or the shell timeout expires.\n"},
    {"ping",
     "NAME\n"
     "  ping - send ICMP-like loopback traffic through /net\n\n"
     "USAGE\n"
     "  ping loopback 1\n"
     "  ping loopback 4\n\n"
     "DESCRIPTION\n"
     "  Uses the stable shell networking path and can also be reached through 'run /bin/ping'. Packets are\n"
     "  emitted as file writes into '/net/tx', looped back, and counted through the network filesystem.\n"},
    {"ps",
     "NAME\n"
     "  ps - print the task table\n\n"
     "USAGE\n"
     "  ps\n\n"
     "DESCRIPTION\n"
     "  Prints PID, parent PID, state, CPU accounting, and command identity for kernel tasks. It is available\n"
     "  directly as a shell command and through 'run /bin/ps'.\n"},
    {"netstat",
     "NAME\n"
     "  netstat - print network counters\n\n"
     "USAGE\n"
     "  netstat\n\n"
     "DESCRIPTION\n"
     "  Prints packet counts, bytes, queue depth, drops, and loopback status from the network filesystem. It is\n"
     "  available directly as a shell command and through 'run /bin/netstat'.\n"},
    {"mouse",
     "NAME\n"
     "  mouse status - inspect the PS/2 mouse integration state\n\n"
     "USAGE\n"
     "  mouse status\n\n"
     "DESCRIPTION\n"
     "  Shows whether a PS/2 mouse was initialized, the current cursor coordinates tracked by packet input,\n"
     "  button mask, and the number of packets seen.\n"},
    {"power",
     "NAME\n"
     "  power - inspect or change the CPU wakeup coalescing policy\n\n"
     "USAGE\n"
     "  power status\n"
     "  power perf\n"
     "  power balanced\n"
     "  power saver\n"
     "  power bench [writes]\n\n"
     "DESCRIPTION\n"
     "  Ports the RESEARCH-OS wakeup-reduction idea into BB. Keyboard delivery and /net transmit are\n"
     "  coalesced in balanced and saver modes so the kernel processes fewer service activations and larger batches.\n\n"
     "  power bench [writes] runs the same live-generated transmit load under all three modes and reports\n"
     "  measured transmit, loopback, fault, activation, batch, PIT-tick, and guest-TSC counters.\n"},
    {"cluster",
     "NAME\n"
     "  cluster - inspect peers and share bounded kernel experiments over VirtIO-Net\n\n"
     "USAGE\n"
     "  cluster status\n"
     "  cluster id <1..255>\n"
     "  cluster run primes <limit: 3..100000>\n"
     "  cluster put <key> <value>\n"
     "  cluster get <key>\n"
     "  cluster objects\n\n"
     "DESCRIPTION\n"
     "  Uses a small versioned Ethernet protocol on QEMU VirtIO-Net. Nodes exchange heartbeats and free-RAM\n"
     "  information, divide a prime-count range across live peers, and replicate small objects into peer RAM.\n"
     "  The object cache is volatile and is not a shared address space or distributed disk filesystem.\n"},
    {"sim",
     "NAME\n"
     "  sim - simulate bursty /net transmit traffic and show flush metrics\n\n"
     "USAGE\n"
     "  sim\n"
     "  sim 32\n"
     "  sim 100\n\n"
     "DESCRIPTION\n"
     "  Enqueues a burst of small writes to '/net/tx' using the current power mode, lets the kernel flush\n"
     "  them naturally, and then prints the updated power and network counters.\n"},
    {"gui",
     "NAME\n"
     "  gui on, gui off - toggle the VGA dashboard shell frame\n\n"
     "USAGE\n"
     "  gui on\n"
     "  gui off\n\n"
     "DESCRIPTION\n"
     "  'gui on' enables the framed dashboard with live counters. The shell screen now supports scrollback.\n"
     "  Use PageUp and PageDown to scroll, and Home or End to jump to the oldest or newest visible output.\n"},
    {"trace",
     "NAME\n"
     "  trace - control execution trace recording and inspection\n\n"
     "USAGE\n"
     "  trace start\n"
     "  trace stop\n"
     "  trace list\n"
     "  trace export <id>\n"
     "  trace stats\n"
     "  traceview <id>\n\n"
     "DESCRIPTION\n"
     "  Starts or stops recording trace events, lists saved sessions, prints trace counters, or shows a\n"
     "  short decoded preview of one recorded session. 'trace export <id>' emits BBTRACE JSONL for the\n"
     "  host-side causal timeline viewer. Events include parent cause IDs where available.\n"},
    {"demo",
     "NAME\n"
     "  demo - record or replay built-in workloads\n\n"
     "USAGE\n"
     "  demo record attack\n"
     "  demo record sysload\n"
     "  demo record netburst\n"
     "  demo replay <session-id>\n\n"
     "  demo replay <session-id> live-faults\n\n"
     "DESCRIPTION\n"
     "  Runs repeatable in-kernel workloads and persists their trace. 'netburst' sends twelve loopback frames;\n"
     "  use 'net fault drop-every N' to inject deterministic drops. Normal replay restores the recorded setting;\n"
     "  the optional live-faults mode keeps the current setting and reports the first differing event.\n"},
    {"proc",
     "NAME\n"
     "  proc, /proc/tasks, /proc/meminfo, /proc/aspace - live kernel process views\n\n"
     "USAGE\n"
     "  proc\n"
     "  cat /proc/tasks\n"
     "  cat /proc/meminfo\n"
     "  cat /proc/aspace\n\n"
     "DESCRIPTION\n"
     "  Shows task state, memory allocator state, and address-space metadata including CR3 roots and user stack tops.\n"},
    {"posix",
     "NAME\n"
     "  posix status - report the current Unix-like surface area\n\n"
     "USAGE\n"
     "  posix status\n\n"
     "DESCRIPTION\n"
     "  Summarizes which parts of a POSIX-like kernel are already present and which parts remain incomplete.\n"},
    {"perf",
     "NAME\n"
     "  perf - print a compact kernel performance matrix\n\n"
     "USAGE\n"
     "  perf\n\n"
     "DESCRIPTION\n"
     "  Shows timer, task, trace, memory, filesystem, and network counters in one line-oriented report.\n"},
};

const char *manual_command_list(void) {
    return all_commands;
}

int manual_print(const char *topic, void (*emit)(const char *text)) {
    if (strcmp(topic, "run") == 0) {
        topic = "execve";
    } else if (strcmp(topic, "mouse status") == 0) {
        topic = "mouse";
    } else if (strcmp(topic, "power status") == 0 || strcmp(topic, "power perf") == 0 ||
               strcmp(topic, "power balanced") == 0 || strcmp(topic, "power saver") == 0 ||
               strcmp(topic, "power bench") == 0) {
        topic = "power";
    } else if (strcmp(topic, "trace start") == 0 || strcmp(topic, "trace stop") == 0 ||
               strcmp(topic, "trace list") == 0 || strcmp(topic, "trace export") == 0 ||
               strcmp(topic, "trace stats") == 0) {
        topic = "trace";
    } else if (strcmp(topic, "demo record") == 0 || strcmp(topic, "demo replay") == 0) {
        topic = "demo";
    }
    if (!topic || !emit) {
        return -1;
    }
    for (unsigned i = 0; i < (sizeof(pages) / sizeof(pages[0])); ++i) {
        if (strcmp(topic, pages[i].topic) == 0) {
            emit(pages[i].body);
            return 0;
        }
    }
    return -1;
}
