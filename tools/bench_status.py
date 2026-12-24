"""Passive input diagnostic for one isolated Proteus v0.7 with Tunuino firmware."""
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


def read_inputs(port):
    pages = []
    for cmd in (b"TNINPUT0", b"TNINPUT1", b"TNINPUT2"):
        data = query(port, cmd)
        if data[:8] != cmd or (pages and data[8:16] != pages[0][8:16]):
            raise ValueError("Inconsistent input snapshot")
        pages.append(data)
    stamp, mask = struct.unpack(">II", pages[0][8:16])
    raw = struct.unpack(">18H", pages[0][16:] + pages[1][16:] + pages[2][16:20])
    levels, pressure = struct.unpack(">II", pages[2][20:28])
    labels = [f"AV{i}" for i in range(1,12)] + ["AT1","AT2","AT3","AT4","VBAT","KN1","KN2"]
    result = {key: value if mask & (1<<i) else None for i,(key,value) in enumerate(zip(labels,raw))}
    for i, name in enumerate(["D1","D2","D3","D4","D5","D6","VR1","VR2","PG1","PG2"]):
        result[name] = (levels >> i) & 1 if mask & (1<<18) else None
    result["baro_hPa"] = pressure / 4096 if mask & (1<<19) else None
    return stamp, result


def read_calibration(port):
    pages = []
    for i in range(6):
        cmd = f"TNCAL00{i}".encode()
        data = query(port, cmd)
        if data[:8] != cmd or (pages and data[8:16] != pages[0][8:16]):
            raise ValueError("Inconsistent calibration snapshot")
        pages.append(data)
    stamp, valid = struct.unpack(">II", pages[0][8:16])
    values = struct.unpack(">20i", b"".join(p[16:] for p in pages[:5]))
    masks = struct.unpack(">4I", pages[5][16:])
    labels = [f"AV{i}_mV" for i in range(1,12)] + [f"AT{i}_ohm" for i in range(1,5)]
    labels += ["VBAT_mV", "KN1_mV", "KN2_mV", "BARO_Pa"]
    readings = {}
    for i, label in enumerate(labels):
        issues = [name for mask,name in zip(masks, ("missing","low","high","profile")) if mask & (1<<i)]
        readings[label] = values[i] if valid & (1<<i) else ",".join(issues) or "invalid"
    readings["supply_faults"] = [s for bit,s in enumerate(("PG1","PG2","PG unknown")) if values[19] & (1<<bit)]
    return stamp, readings


SOURCES = ("OFF", "D1", "D2", "D3", "D4", "D5", "D6", "VR1", "VR2")


PATTERNS = {"GM_7X":5,"SUBARU_EZ30":12,"36_2_2_2":23,"ROVER_K":26,"DODGE_NEON_2003_CRANK":32,"HONDA_K_CRANK_12_1":46,"NISSAN_HR":84,"HONDA_J30A2_24_1_1":87,"JEEP_EVD_36_2_2":92,"SUZUKI_36_2_2":100}

def trigger_status(port, args):
    if args.trigger:
        code = SOURCES.index(args.trigger) | (64 if args.cam_wheel else 0) | (128 if args.falling else 0)
        home = SOURCES.index(args.home) | (128 if args.home_falling else 0)
        cmd = b"TNTR" + bytes([code, home, args.teeth, args.missing])
        ack = query(port, cmd)
        if ack[:8] != cmd or ack[8] != 1:
            raise ValueError("Unsupported trigger selection")
    data = query(port, b"TNRPM001")
    if data[:8] != b"TNRPM001":
        raise ValueError("Invalid trigger reply")
    flags, fault, tooth, rpm, period, losses, edges, homes = struct.unpack(">BBH5I", data[8:])
    return dict(enabled=bool(flags&1), monitor_only=bool(flags&8), crank_sync=bool(flags&2),
                cycle_sync=bool(flags&4), fault=fault, tooth=tooth, rpm=rpm,
                reference_us=period, losses=losses, trigger_edges=edges, home_edges=homes)


if __name__ == "__main__":
    import serial
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="Application CDC port, e.g. COM5")
    parser.add_argument("--pattern", choices=PATTERNS)
    parser.add_argument("--trigger", choices=SOURCES, help="Override volatile input selection (board default D1)")
    parser.add_argument("--home", choices=SOURCES, default="OFF")
    parser.add_argument("--teeth", type=int, default=0)
    parser.add_argument("--missing", type=int, default=0)
    parser.add_argument("--cam-wheel", action="store_true")
    parser.add_argument("--falling", action="store_true")
    parser.add_argument("--home-falling", action="store_true")
    args = parser.parse_args()
    if args.pattern:
        if args.trigger=="OFF" or args.teeth or args.missing or args.home!="OFF" or args.cam_wheel or args.falling or args.home_falling:
            parser.error("Patterns require a rising primary input alone")
        args.teeth, args.missing = PATTERNS[args.pattern], 255
    elif args.missing==255:
        parser.error("Use --pattern")
    if not args.trigger and (args.teeth or args.missing or args.home!="OFF" or args.cam_wheel or args.falling or args.home_falling):
        args.trigger="D1"
    with serial.Serial(args.port, 115200, timeout=2, write_timeout=2) as device:
        version, uid, counters = inspect(device)
        if args.pattern and tuple(map(int,version.split("."))) < (0,1,11):
            parser.error("Patterns require 0.1.11 or later")
        print("Proteus F427 v0.7", version, uid)
        if tuple(map(int, version.split("."))) >= (0,1,8):
            print("Snapshot ms, raw ADC counts, logic levels and barometer:", read_inputs(device))
        if tuple(map(int, version.split("."))) >= (0,1,9):
            print("Calibrated snapshot:", read_calibration(device))
        if tuple(map(int, version.split("."))) >= (0,1,10):
            import time
            print(trigger_status(device, args))
            args.trigger = None
            for _ in range(5):
                time.sleep(.2)
                print(trigger_status(device, args))
        print("Uptime ms: %d  Queries: %d  CRC errors: %d" % counters)
