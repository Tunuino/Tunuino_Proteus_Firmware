"""Read-only diagnostic for one isolated Proteus v0.7 with Tunuino firmware."""
import argparse
import struct
import zlib


def frame(body):
    return struct.pack(">H", len(body)) + body + struct.pack(">I", zlib.crc32(body))


def query(port, command):
    port.write(frame(command))
    packet = port.read(38)
    if len(packet) != 38 or packet != frame(packet[2:-4]):
        raise ValueError("Missing or corrupt response to " + command.decode())
    return packet[2:-4]


def inspect(port):
    identity = query(port, b"TUNUINO?")
    if identity[:13] != b"\0TUNUINO\1\1\1\0\7":
        raise ValueError("Unexpected board or protocol")
    version = tuple(identity[13:16])
    if version < (0, 1, 6):
        raise ValueError("TNSTAT01 needs firmware 0.1.6 or later")
    stats = query(port, b"TNSTAT01")
    if stats[:8] != b"TNSTAT01" or stats[20:] != identity[20:]:
        raise ValueError("Unexpected response or UID mismatch")
    if version >= (0, 1, 7):
        result = query(port, b"TNCORE01")
        if result[:8] != b"TNCORE01" or result[20:] != identity[20:]:
            raise ValueError("Invalid core report")
        required, passed = struct.unpack(">II", result[8:16])
        if required != 63 or passed != required:
            raise ValueError(f"Core self-test failed: {passed:#x}/{required:#x}")
    return ".".join(map(str, version)), identity[20:].hex().upper(), struct.unpack(">III", stats[8:20])


if __name__ == "__main__":
    import serial
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="Application CDC port, e.g. COM5")
    args = parser.parse_args()
    with serial.Serial(args.port, 115200, timeout=2, write_timeout=2) as device:
        version, uid, counters = inspect(device)
        print("Proteus F427 v0.7", version, uid)
        print("Uptime ms: %d  Queries: %d  CRC errors: %d" % counters)
