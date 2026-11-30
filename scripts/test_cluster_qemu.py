#!/usr/bin/env python3
"""End-to-end check for two BumbelBee guests connected by QEMU's UDP socket netdev."""

import os
import pty
import select
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent
IMAGE = ROOT / "build" / "os-image.bin"
QEMU = os.environ.get("QEMU", "qemu-system-x86_64")


class Guest:
    def __init__(self, node_id: int, remote_port: int, local_port: int, mac: str, disk: Path):
        self.node_id = node_id
        self.master, slave = pty.openpty()
        command = [
            QEMU, "-m", "128M", "-drive", f"file={disk},format=raw,if=ide",
            "-serial", "stdio", "-monitor", "none", "-display", "none", "-no-reboot",
            "-netdev", f"socket,id=mesh0,udp=127.0.0.1:{remote_port},localaddr=127.0.0.1:{local_port}",
            "-device", f"virtio-net-pci,disable-modern=on,netdev=mesh0,mac={mac}",
        ]
        self.process = subprocess.Popen(
            command, stdin=slave, stdout=slave, stderr=slave, close_fds=True
        )
        os.close(slave)
        os.set_blocking(self.master, False)
        self.log = bytearray()

    def close(self) -> None:
        if self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait(timeout=3)
        os.close(self.master)

    def command(self, text: str) -> None:
        os.write(self.master, (text + "\n").encode("ascii"))


def pump(guests: list[Guest], timeout: float = 0.1) -> None:
    readers = [guest.master for guest in guests if guest.process.poll() is None]
    if not readers:
        return
    for fd in select.select(readers, [], [], timeout)[0]:
        guest = next(item for item in guests if item.master == fd)
        try:
            guest.log.extend(os.read(fd, 65536))
        except BlockingIOError:
            pass
        except OSError:
            # PTY masters return EIO when QEMU exits and closes its slave end.
            pass


def wait_for(guests: list[Guest], guest: Guest, needle: bytes, timeout: float) -> None:
    deadline = time.monotonic() + timeout
    while needle not in guest.log and time.monotonic() < deadline:
        if guest.process.poll() is not None:
            break
        pump(guests, 0.1)
    if needle not in guest.log:
        excerpt = bytes(guest.log[-5000:]).decode("utf-8", "replace")
        raise RuntimeError(
            f"node {guest.node_id} did not print {needle.decode(errors='replace')!r}; "
            f"QEMU exit={guest.process.poll()}\n{excerpt}"
        )


def wait_for_since(
    guests: list[Guest], guest: Guest, needle: bytes, start: int, timeout: float
) -> None:
    deadline = time.monotonic() + timeout
    while needle not in guest.log[start:] and time.monotonic() < deadline:
        if guest.process.poll() is not None:
            break
        pump(guests, 0.1)
    if needle not in guest.log[start:]:
        excerpt = bytes(guest.log[-5000:]).decode("utf-8", "replace")
        raise RuntimeError(
            f"node {guest.node_id} did not print {needle.decode(errors='replace')!r}; "
            f"QEMU exit={guest.process.poll()}\n{excerpt}"
        )


def main() -> int:
    if not IMAGE.exists():
        print("build the image first with: make all", file=sys.stderr)
        return 2
    temp = tempfile.TemporaryDirectory(prefix="bb-cluster-test-")
    root = Path(temp.name)
    image1 = root / "node1.img"
    image2 = root / "node2.img"
    shutil.copyfile(IMAGE, image1)
    shutil.copyfile(IMAGE, image2)
    node1 = Guest(1, 4455, 4454, "52:54:00:bb:00:01", image1)
    node2 = Guest(2, 4454, 4455, "52:54:00:bb:00:02", image2)
    guests = [node1, node2]
    try:
        wait_for(guests, node1, b"BB> ", 20)
        wait_for(guests, node2, b"BB> ", 20)
        time.sleep(2)
        online1 = b"node=2 state=ONLINE"
        online2 = b"node=1 state=ONLINE"
        deadline = time.monotonic() + 12
        while time.monotonic() < deadline:
            start1 = len(node1.log)
            node1.command("cluster status")
            wait_for_since(guests, node1, b"BB> ", start1, 3)
            start2 = len(node2.log)
            node2.command("cluster status")
            wait_for_since(guests, node2, b"BB> ", start2, 3)
            if online1 in node1.log[start1:] and online2 in node2.log[start2:]:
                break
            time.sleep(0.25)
        else:
            wait_for(guests, node1, online1, 0)
            wait_for(guests, node2, online2, 0)

        node1.command("cluster run primes 1000")
        wait_for(guests, node1, b"COMPLETE prime_count_below(1000)=168 contributors=2", 10)
        wait_for(guests, node2, b"computing job", 5)

        node1.command("cluster put showcase distributed-ram")
        wait_for(guests, node1, b"replicas_acknowledged=1 requested=1", 8)
        wait_for(guests, node2, b"replicated into node 2 RAM", 5)
        node2.command("cluster objects")
        wait_for(guests, node2, b"showcase = distributed-ram", 5)
        print("cluster QEMU integration passed: discovery, distributed prime count, RAM replication")
        return 0
    except Exception as error:
        print(error, file=sys.stderr)
        if "Operation not permitted" in str(error):
            print("This test needs local UDP socket support; the current sandbox blocks QEMU socket netdevs.", file=sys.stderr)
        return 1
    finally:
        for guest in guests:
            guest.close()
        temp.cleanup()


if __name__ == "__main__":
    raise SystemExit(main())
