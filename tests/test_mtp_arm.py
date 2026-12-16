"""Test uMTPrd with MTP packets. No USB hardware or physical mount implied."""
import os
from pathlib import Path
import shutil
import socket
import struct
import subprocess
import sys
import tempfile


def pack(fmt, *args):
    return struct.pack("<" + fmt, *args)


def receive(channel):
    data = bytearray(channel.recv(65536))
    while not data:  # Zero-length USB packet after an exact multiple.
        data.extend(channel.recv(65536))
    size, kind, code, transaction = struct.unpack_from("<IHHI", data)
    while len(data) < size:
        data.extend(channel.recv(65536))
    return kind, code, transaction, data[12:]


def session(root, upload):
    pairs = [socket.socketpair(type=socket.SOCK_SEQPACKET) for _ in range(4)]
    host, device = zip(*pairs)
    for channel in host:
        channel.settimeout(5)
    env = {f"EP{i}": str(s.fileno()) for i, s in enumerate(device)}

    def command(op, tid, *params, payload=None):
        host[2].send(pack("IHHI" + "I"*len(params), 12+4*len(params), 1, op, tid, *params))
        if payload is not None:
            data = pack("IHHI", 12+len(payload), 2, op, tid) + payload
            for i in range(0, len(data), 32768):
                host[2].send(data[i:i+32768])
        kind, code, transaction, body = receive(host[1])
        if kind == 2:
            kind, code, transaction, _ = receive(host[1])
        assert (kind, code, transaction) == (3, 0x2001, tid), (op, code)
        return body

    args = ["unshare", "--map-user=1003", "--map-group=1001", "--keep-caps",
            "chroot", root, "/qemu-arm", "-cpu", "arm926", "-U", "LD_LIBRARY_PATH",
            "-E", "LD_PRELOAD=/ep.so", "/usr/sbin/umtprd"]
    with subprocess.Popen(args, pass_fds=[s.fileno() for s in device], env=os.environ | env) as proc:
        try:
            for _ in range(2):  # FunctionFS descriptors and strings
                assert host[0].recv(1024)
            host[0].send(pack("8xB3x", 2))  # ENABLE
            command(0x1002, 0, 1)  # OpenSession
            count, store = struct.unpack("<II", command(0x1004, 1))
            assert count == 1
            assert "DATA".encode("utf-16le") in command(0x1005, 2, store)
            handles = command(0x1007, 3, store, 0, 0xffffffff)
            if upload:
                name = "large.bin\0"
                info = (pack("IHHI40xB", store, 0x3000, 0, len(upload), len(name)) +
                        name.encode("utf-16le") + bytes(3))
                reply = command(0x100c, 4, store, 0xffffffff, payload=info)
                _, _, handle = struct.unpack("<III", reply)
                command(0x100d, 5, payload=upload)
            else:
                count, handle = struct.unpack("<II", handles)
                assert count == 1
            result = command(0x1009, 6, handle)  # GetObject
            command(0x1003, 7)
            host[0].send(pack("8xB3x", 3))  # DISABLE
            return result
        finally:
            proc.kill()
            for pair in pairs:
                for channel in pair:
                    channel.close()


with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    for name in ("etc/umtprd", "lib", "usr/sbin"):
        shutil.copytree(Path(sys.argv[1]) / name, root / name, symlinks=True)
    (root / "run/flip-data").mkdir(parents=True)
    shutil.copyfile(shutil.which("qemu-arm"), root / "qemu-arm")
    (root / "qemu-arm").chmod(0o755)
    subprocess.run(["zig", "cc", "-target", "arm-linux-musleabi", "-mcpu=arm926ej_s",
                    "-shared", "-fPIC", "-Os", Path(__file__).with_name("mtp_endpoints.c"),
                    "-o", root / "ep.so"], check=True)
    content = os.urandom(5 * 1024**2 + 127)
    assert session(root, content) == content
    assert (root / "run/flip-data/large.bin").read_bytes() == content
    assert session(root, None) == content
    print("PASS: ARM MTP upload, download and responder restart, 5243007 bytes")
