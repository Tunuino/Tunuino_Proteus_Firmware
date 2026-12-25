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


def wb_pack(cfg):
    av,wide,rail=cfg["map_av"],cfg["lambda_av"],cfg["map_rail"]
    if not (1<=av<=11 and 1<=wide<=11 and av!=wide and rail in (0,1,2)):
        raise ValueError("Choose distinct AV1..AV11 channels and MAP rail 0, 1 or 2")
    out=struct.pack(">4s4B",b"WB01",av-1,wide-1,rail,0)
    for name,lo,hi in (("map_mv_pa",1,2000000),("lambda_mv_milli",100,5000)):
        pts=cfg[name]
        if not 2<=len(pts)<=15 or any(not 0<=x<=5000 or not lo<=y<=hi for x,y in pts):
            raise ValueError(name)
        direction=1 if pts[1][1]>pts[0][1] else -1
        if any(b[0]<=a[0] or direction*(b[1]-a[1])<=0 for a,b in zip(pts,pts[1:])):
            raise ValueError("Invalid curve: "+name)
        out+=(struct.pack(">I",len(pts))+b"".join(struct.pack(">II",*point) for point in pts)).ljust(124,bytes(1))
    return out

def wb_io(port,uid,edit=None,revision=0):
    serial=bytes.fromhex(uid)
    cmd=(b"TNWBGET1" if edit is None else b"TNWBPUT1")+serial+struct.pack("<I",revision)+(edit or b"")
    port.write(frame(cmd.ljust(2056,bytes(1))))
    packet=port.read(2062)
    if len(packet)!=2062 or frame(packet[2:-4])!=packet or packet[2:22]!=b"TNWBLIN1"+serial:
        raise ValueError("WB01 rejected or not confirmed")
    ms,status,pa,lam=struct.unpack_from(">4I",packet,282)
    return struct.unpack_from("<I",packet,22)[0],packet[26:282],dict(ms=ms,status=status,
        map_kpa=None if status&1 else pa/1000,lambda_value=None if status&2 else lam/1000)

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


PATTERNS = {
    "CATALYST":187, "EVO_X":188, "QG18":189, "K12B":190, "M15A_KFVE":191,
    "VIPER_GEN1_HOME":186, "3A92_HOME":183, "6G75_HOME":184, "TIIDA_HOME":185,
    "YJ_HOME":178, "OM501_HOME":179, "M42_HOME":180, "M42_INV_HOME":181, "6G72_HOME":182,
    "LOTUS_HOME":174, "GSX_HOME":175, "VQ30_HOME":176, "VQ35_HOME":177,
    "NGC_CRANK":170, "VIPER_RPM":171, "LT1_LOW":172, "G13B_CAM":173,
    "1KRVET":166, "DSM_CRANK":167, "K20Z4":168, "K6A_YH6":169,
    "LS_1X":162, "LS_CRANK":163, "LT5_CRANK":164, "GSX1400_CRANK":165,
    "MITSU_42_RPM":158, "MITSU_42_INV_RPM":159, "6G72_RPM":160, "VQ30_CRANK":161,
    "YJ_VR":154, "OM501_CRANK":155, "TIIDA_16":156, "VQ35_CRANK":157,
    "NB_OLD":150, "RENIX_66_LOG":151, "EJ25_EARLY":152, "ROVER_V8":153,
    "MIRA_JB":148, "RENIX_VR_HOME":149,
    "AUTO_3_BEFORE":144, "LOTUS_6_AFTER":145, "YAMAHA_4_AFTER":146, "YAMAHA_4_BEFORE":147,
    "HIGH_COMPRESSION":140, "RX8_36":141, "3A92_CRANK":142, "WRANGLER_06":143,
    "RENIX_EVEN":135, "MINI_SPI_SYM":136, "TDI_SYM":137,
    "NB_70_110_CAM":138, "K20A2_CAM":139,
    "ALTERNATING_TRIG_HOME":128,
    "MULTI_ON_CAM":129, "EVO_4G63":130, "F20C_AP1":131,
    "MEASURED_HOME":132, "BMW_S14":134,
    "CBR1000RR":125,"SPLIT_36_1_1":126,"SPLIT_60_2_2":127,
    "MERCURY_BBC":121, "VOLVO_DJET_4":122, "VOLVO_DJET_6":123, "AUDI_5":124,
    "SINGLE_360": 110,
    "SINGLE_720": 111,
    "POLARIS_6_1": 112,
    "PLUS_3_BEFORE": 113,
    "PLUS_4_BEFORE": 114,
    "PLUS_4_AFTER": 115,
    "PLUS_6_AFTER": 116,
    "PLUS_8_BEFORE": 117,
    "PLUS_8_AFTER": 118,
    "PLUS_36_BEFORE": 119,
    "PLUS_36_AFTER": 120,
    "FORD_ASPIRE": 1,
    "DODGE_NEON_1995": 2,
    "MAZDA_MIATA_NA": 3,
    "VVT_FORD_COYOTE": 4,
    "GM_7X": 5,
    "DAIHATSU_3_CYL": 6,
    "MAZDA_SOHC_4": 7,
    "MERCEDES_2_SEGMENT": 10,
    "SUBARU_EZ30": 12,
    "VVT_MAZDA_SKYACTIV": 13,
    "DODGE_NEON_2003_CAM": 14,
    "MAZDA_DOHC_1_4": 15,
    "ONE_PLUS_ONE": 16,
    "DODGE_RAM": 19,
    "BENELLI_TRE": 21,
    "DODGE_STRATUS": 22,
    "36_2_2_2": 23,
    "NISSAN_SR20VE": 24,
    "ROVER_K": 26,
    "GM_24x_5": 27,
    "HONDA_CBR_600": 28,
    "NISSAN_K11": 29,
    "CHRYSLER_NGC_36_2_2": 30,
    "3_1_CAM": 31,
    "DODGE_NEON_2003_CRANK": 32,
    "MIATA_VVT": 33,
    "MITSU_4G63_CAM": 34,
    "SUBARU_7_6": 36,
    "JEEP_18_2_2_2": 37,
    "12_TOOTH_CRANK": 38,
    "FORD_TFI_PIP_6": 39,
    "JEEP_4_CYL": 40,
    "FIAT_IAW_P8": 41,
    "FORD_ST170": 42,
    "VVT_MIATA_NB": 43,
    "RENIX_44_2_2": 44,
    "RENIX_66_2_2_2": 45,
    "HONDA_K_CRANK_12_1": 46,
    "VVT_BOSCH_QUICK_START": 47,
    "SUBARU_SVX": 49,
    "SUZUKI_K6A": 50,
    "VVT_SUBARU_7_WITHOUT_6": 51,
    "NISSAN_MR18_CAM_VVT": 52,
    "TRI_TACH": 53,
    "GM_60_2_2_2": 54,
    "SKODA_FAVORIT": 55,
    "VVT_BARRA_3_PLUS_1": 56,
    "KAWA_KX450F": 57,
    "NISSAN_VQ35": 58,
    "VVT_NISSAN_VQ35": 59,
    "NISSAN_VQ30": 60,
    "NISSAN_QR25": 61,
    "VVT_MITSUBISHI_3A92": 62,
    "SUBARU_SVX_CRANK_1": 63,
    "SUBARU_SVX_CAM_VVT": 64,
    "FORD_TFI_PIP_8": 65,
    "SUZUKI_G13B": 66,
    "HONDA_K_CAM_4_1": 67,
    "NISSAN_MR18_CRANK": 68,
    "36_2_1": 70,
    "36_2_1_1": 71,
    "3_TOOTH_CRANK": 72,
    "GM_24x_3": 74,
    "60_2_2_F3R": 75,
    "MITSU_4G63_CRANK": 76,
    "60DEG_TOOTH": 77,
    "VVT_MITSUBISHI_4G69": 78,
    "VVT_MITSU_6G72": 79,
    "6_TOOTH_CRANK": 80,
    "DAIHATSU_4_CYL": 81,
    "VVT_MAZDA_L": 82,
    "NISSAN_HR": 84,
    "ARCTIC_CAT": 85,
    "NISSAN_HR_CAM_IN": 86,
    "HONDA_J30A2_24_1_1": 87,
    "CHRYSLER_PHASER_v8": 90,
    "TOYOTA_3_TOOTH_UZ": 91,
    "JEEP_EVD_36_2_2": 92,
    "JEEPRENIX_66_2_2_2": 93,
    "SUBARU_7_6_CRANK": 94,
    "SUZUKI_G16B": 95,
    "VIPER_V10_CRANK": 96,
    "VVT_MITSUBISHI_6G75": 97,
    "BMW_VANOS_RELUCTOR": 98,
    "GM_LT1_OPTISPARK_8": 99,
    "SUZUKI_36_2_2": 100,
    "NISSAN_VK56DE": 101,
    "NISSAN_VK56DE_CAM": 102,
    "CHRYSLER_PHASER_v6": 103,
}
DUAL = {186,183,184,185,178,179,180,181,182,174,175,176,177,166,168,162,150,151,152,149,143,138,139,129,130,131,132,134,128,125,122,123,124,1, 3, 15, 16, 19, 31, 36, 37, 40, 49, 54, 63, 64}
OPTIONAL_HOME = {140,135,136,137,126,127,121,110, 112, *range(113,121), 2, 5, 10, 12, 21, 23, 26, 27, 32, 33, 38, 44, 45, 46, 53, 55, 57, 58, 61, 62, 68, 70, 71, 72, 74, 75, 76, 77, 80, 84, 87, 92, 93, 94, 96, 100, 101}

def angle10(value):
    from decimal import Decimal
    angle = Decimal(value)*10
    if not angle.is_finite() or not 0 <= angle < 7200 or angle != int(angle):
        raise ValueError("Expected 0.0 to 719.9 degrees in 0.1 degree increments")
    return int(angle)

def tdc_status(port,offset,flip):
    cmd=b"TNTD"+struct.pack(">HBB",offset,flip,0)
    data=query(port,cmd)
    if data[:8]!=cmd or data[8]>2:
        raise ValueError("Invalid TDC reply")
    if not data[8]:
        return "No synchronized reference"
    angle,raw,rpm,edges,homes=struct.unpack(">5I",data[12:])
    return dict(last_edge_deg_ATDC=angle/10,reference_deg=raw/10,
                span_deg=data[8]*360,rpm=rpm,primary=edges,secondary=homes)

def map_data(cfg):
    if cfg.get("stored_maps") is True:
        if any(k in cfg for k in ("maps","rpm_axis","map_axis_pa","ve_milli","lambda_milli","advance_cdeg")):
            raise ValueError("Select stored maps or supplied tables")
        return b""
    encoded=[]
    extended="maps" in cfg
    for name in ("ve_milli","lambda_milli","advance_cdeg"):
        table=cfg["maps"][name] if "maps" in cfg else cfg
        x,y=table["rpm_axis"],table["map_axis_pa"]
        for axis in (x,y):
            if not 1<=len(axis)<=20 or sorted(set(axis))!=axis or axis[0]<0:
                raise ValueError("Each map axis requires 1 to 20 strictly increasing non-negative points")
        cells=table["values"] if "maps" in cfg else cfg[name]
        if len(cells)!=len(x)*len(y):raise ValueError("Invalid map size")
        extended |= max(len(x),len(y))>8
        encoded.extend([len(x),len(y)]+x+y+cells)
    return struct.pack(">%di"%len(encoded),*encoded) if extended else b""

def upload_maps(port,serial,data):
    crc=zlib.crc32(data)
    for offset in range(0,len(data),2000):
        meta=serial+struct.pack(">III",len(data),offset,crc)
        port.write(frame((b"TNMAPUT1"+meta+data[offset:offset+2000]).ljust(2056,b"\0")))
        reply=port.read(2062)
        if reply!=frame((b"TNMAPOK1"+meta).ljust(2056,b"\0")):
            raise ValueError("Map transfer rejected at byte %d"%offset)

def schedule_payload(cfg):
    data=map_data(cfg)
    if cfg.get('stored_maps') is True:
        x=y=[]
        tail=bytes(4)
    elif data:
        x=y=[]
        tail=struct.pack(">I",zlib.crc32(data))
    else:
        x,y=cfg["rpm_axis"],cfg["map_axis_pa"]
        values=x+y+cfg["ve_milli"]+cfg["lambda_milli"]+cfg["advance_cdeg"]
        tail=struct.pack(">%di"%len(values),*values)
    fields=("displacement_cc","map_pa","iat_kelvin","stoich_milli","flow_cc_min",
            "density_mg_ml","dead_us","dwell_us","injection_btdc_cdeg")
    live="sensors" in cfg
    if live:
        if any(k in cfg for k in ("map_pa","iat_kelvin","dead_us","dwell_us")):
            raise ValueError("Remove simulated values when using sensors")
        cfg=dict(cfg,map_pa=0,iat_kelvin=0,dead_us=0,dwell_us=0)
    payload=struct.pack(">9I4B",*(cfg[k] for k in fields),
                       ("start","center","end").index(cfg["reference"]),len(x),len(y),int(live)+(2 if data else 4 if cfg.get('stored_maps') is True else 0))+tail
    if not live:return payload
    spec=cfg["sensors"]
    av,at,rail=spec["map_av"],spec["iat_at"],spec["map_rail"]
    if not (1<=av<=11 and 1<=at<=4 and rail in (0,1,2)):raise ValueError("Invalid sensor channel")
    payload=payload.ljust(872,b"\0")+struct.pack(">4s4B",b"SD01",av-1,at+10,rail,0)
    for name in ("map_mv_pa","iat_ohm_mk","dead_mv_us","dwell_mv_us"):
        points=spec[name]
        if not 2<=len(points)<=16 or any(a[0]>=b[0] for a,b in zip(points,points[1:])):
            raise ValueError("Invalid axis: "+name)
        payload+=(struct.pack(">I",len(points))+b"".join(struct.pack(">II",*point) for point in points)).ljust(132,b"\0")
    return payload

def cylinder_status(port,uid,record,order,stroke,angles=None,preview=None,timed=0):
    if stroke not in (2,4) or not 1<=len(order)<=12 or order[0]!=1 or sorted(order)!=list(range(1,len(order)+1)):
        raise ValueError("Invalid firing order or stroke")
    if angles is not None and (len(angles)!=len(order) or angles[0]!=0 or sorted(set(angles))!=angles or angles[-1]>=stroke*18000):
        raise ValueError("Invalid manual TDC angles in centidegrees")
    serial=bytes.fromhex(uid)
    cmd=b"TNCYGET1"+serial+bytes(4)+record+bytes([int(stroke==2),len(order),int(angles is not None)])+bytes(order).ljust(12,bytes(1))
    if angles is not None: cmd+=struct.pack(">"+str(len(order))+"I",*angles)
    if preview is not None:
        data=map_data(preview)
        if data and timed not in (2,4):upload_maps(port,serial,data)
        cmd=b"TNSCGET1"+cmd[8:].ljust(91,bytes(1))+bytes([timed])+schedule_payload(preview)
    port.write(frame(cmd.ljust(2056,bytes(1))))
    packet=port.read(2062)
    if len(packet)!=2062 or frame(packet[2:-4])!=packet or packet[2:22]!=(b"TNSCLIN1" if preview is not None else b"TNCYLIN1")+serial or packet[26:38]!=record:
        raise ValueError("Cylinder reference unavailable")
    state,last,nxt=packet[38:41]
    if timed:
        code,done,total,_,peak=struct.unpack_from(">4BI",packet,446)
        if code>5 or done>total or total>48:raise ValueError("Invalid timer status")
        result=dict(timer=("idle","running","done","sync_lost","late","bad_pair")[code],
                    executed=done,total=total,max_late_us=peak,sync_state=state)
        if timed in (2,3,4):
            updates,events=struct.unpack_from(">II",packet,454)
            if updates:result.update(teeth=updates,events=events)
            if packet[462]==1 and updates:
                def names(offset):
                    bits=int.from_bytes(packet[offset:offset+3],"big")
                    return [("IGN" if k%2 else "LS")+str(k//2+1) for k in range(24) if bits&(1<<k)]
                result.update(mcu_high=names(463),mcu_seen_high=names(466))
        return result
    if state==0:return "No synchronized edge" 
    if state==1:return "720 degree phase required"
    if preview is not None:
        if state!=2 or last!=4*len(order):raise ValueError("Invalid preview")
        period,pulse,dwell,rpm,pos=struct.unpack_from(">5I",packet,42)
        events=[]
        for i in range(last):
            us,cyl,kind=struct.unpack_from(">IBB",packet,62+i*8)
            if cyl not in order or kind>3:raise ValueError("Invalid event")
            events.append((us,cyl,("injector_open","injector_close","dwell_start","spark")[kind]))
        return dict(period_us=period,pulse_us=pulse,dwell_us=dwell,rpm=rpm,position_cdeg=pos,events=events)
    if state!=2 or last not in order or nxt not in order:raise ValueError("Invalid cylinder reply")
    angle,since,until,rpm=struct.unpack_from(">4I",packet,42)
    return dict(last_edge_deg=angle/100,previous_tdc=last,deg_since=since/100,next_tdc=nxt,deg_until=until/100,rpm=rpm)

def calibration(port,uid,revision=0,value=None):
    command=b"TNTDGET1" if value is None else b"TNTDPUT1"
    serial=bytes.fromhex(uid)
    port.write(frame(command+serial+struct.pack("<I",revision)+(value or b"").ljust(2032,b"\0")))
    packet=port.read(2062)
    if len(packet)!=2062 or frame(packet[2:-4])!=packet or packet[2:22]!=b"TNNOTE01"+serial:
        raise ValueError("TDC storage unavailable, locked or revision conflict")
    return struct.unpack_from("<I",packet,22)[0],packet[26:38]

def trigger_status(port, args):
    if args.trigger:
        code = SOURCES.index(args.trigger) | (64 if args.cam_wheel else 0) | (128 if args.falling else 0)
        home = SOURCES.index(args.home) | (128 if args.home_falling else 0)
        cmd = b"TNTR" + bytes([code, home, args.teeth, args.missing])
        if getattr(args,"extra_angle",None) is not None:
            cmd = b"TNEX" + struct.pack(">BBH",code | home<<4,args.teeth,args.extra_angle)
        if getattr(args,"cam_input",None) and args.teeth==124:
            cmd=b"TNAD"+bytes([code,home,SOURCES.index(args.cam_input),0])
        args.key=cmd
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


def output_check(port,uid):
    serial=bytes.fromhex(uid)
    port.write(frame((b"TNIOCHK1"+serial).ljust(2056,bytes(1))))
    packet=port.read(2062)
    if len(packet)!=2062 or frame(packet[2:-4])!=packet or packet[2:23]!=b"TNIOOBS1"+serial+bytes([7]):
        raise ValueError("Invalid output observation or ECU locked")
    flags=packet[23]
    mv=int.from_bytes(packet[26:30],"big")
    pads=packet[30:54]
    if flags>15 or any(x>7 for x in pads):raise ValueError("Unknown observation flags")
    return flags,mv,pads

def output_map(port,uid,n):
    if not 1<=n<=12:raise ValueError("Invalid cylinder count")
    serial=bytes.fromhex(uid)
    port.write(frame((b"TNOUTGET"+serial+bytes([n])).ljust(2056,bytes(1))))
    packet=port.read(2062)
    if len(packet)!=2062 or frame(packet[2:-4])!=packet or packet[2:26]!=b"TNOUTMAP"+serial+bytes([n,7,0,0]):
        raise ValueError("Proteus output map unavailable")
    rows=[]
    pads=set()
    cavities=set()
    for i in range(2*n):
        cyl,kind,bank,bit,j=packet[26+5*i:31+5*i]
        if (cyl,kind)!=(1+i//2,i%2) or bank not in b"BCDG" or bit>15 or not 1<=j<=35 or (bank,bit) in pads or j in cavities:
            raise ValueError("Invalid output mapping")
        pads.add((bank,bit))
        cavities.add(j)
        rows.append((cyl,("IGN" if kind else "LS")+str(cyl),f"P{chr(bank)}{bit}",j))
    return rows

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
    parser.add_argument("--first-tooth-btdc",type=angle10)
    parser.add_argument("--flip-cycle",action="store_true")
    parser.add_argument("--extra-angle",type=angle10,help="Separation from adjacent regular tooth (degrees)")
    parser.add_argument("--cam-input",choices=SOURCES[1:7])
    group=parser.add_mutually_exclusive_group()
    group.add_argument("--save-tdc",action="store_true")
    group.add_argument("--use-saved-tdc",action="store_true")
    parser.add_argument("--crank-teeth",type=int)
    parser.add_argument("--gap-separation",type=int)
    parser.add_argument("--cam-teeth",type=int)
    parser.add_argument("--home-gaps",type=int,nargs="+")
    parser.add_argument("--firing-order",type=int,nargs="+")
    parser.add_argument("--stroke",type=int,choices=(2,4))
    parser.add_argument("--tdc-cdeg",type=int,nargs="+")
    parser.add_argument("--schedule-json",help="Cycle calculation with sensor curves or explicit simulated inputs")
    parser.add_argument("--timer-test",action="store_true",help="Run one virtual cycle on TIM2 without pin outputs")
    parser.add_argument("--continuous-test",action="store_true",help="Track teeth on TIM2 for five seconds, virtual outputs")
    parser.add_argument("--output-check",action="store_true",help="Read MCU levels and supply without driving any outputs")
    parser.add_argument("--output-map",type=int,choices=range(1,13),metavar="CYLINDERS",
                        help="Read Proteus v0.7 cylinder wiring only, without changing settings")
    parser.add_argument("--wb-status",action="store_true",help="Read calibrated MAP and external lambda")
    parser.add_argument("--wb-save",metavar="JSON",help="Save both calibration curves for the UID specified in the file")
    args = parser.parse_args()
    if args.continuous_test:args.timer_test=True
    if args.timer_test and not args.schedule_json:parser.error("--timer-test requires --schedule-json")
    preview=None
    if args.schedule_json:
        import json
        if not args.firing_order:parser.error("--schedule-json requires --firing-order")
        with open(args.schedule_json,encoding="utf8") as f:preview=json.load(f)
        schedule_payload(preview)
    if args.firing_order or args.stroke or args.tdc_cdeg:
        if not (args.firing_order and args.stroke and args.use_saved_tdc):
            parser.error("Cylinder diagnostics require --use-saved-tdc, --stroke and --firing-order")

    if args.save_tdc and args.first_tooth_btdc is None:
        parser.error("--save-tdc requires --first-tooth-btdc")
    if args.use_saved_tdc and args.first_tooth_btdc is not None:
        parser.error("Choose stored or temporary angle")
    if (args.pattern in ("AUDI_5","BMW_S14"))!=bool(args.cam_input):
        parser.error("AUDI_5 and BMW_S14 require --cam-input")
    if args.cam_input and {args.trigger,args.home}!={"VR1","VR2"}:
        parser.error("Three-channel patterns require separate VR inputs")
    if args.flip_cycle and args.first_tooth_btdc is None:
        parser.error("--flip-cycle requires --first-tooth-btdc")
    if (113<=PATTERNS.get(args.pattern,0)<=120)!=(args.extra_angle is not None):
        parser.error("Use --extra-angle only and always with PLUS patterns")
    if (args.pattern in ("CBR1000RR","BMW_S14"))!=(args.crank_teeth is not None):
        parser.error("CBR1000RR and BMW_S14 require --crank-teeth")
    if (args.pattern in ("SPLIT_36_1_1","SPLIT_60_2_2"))!=(args.gap_separation is not None):
        parser.error("Split gaps require --gap-separation in nominal pitches")
    if args.pattern in ("CBR1000RR","SPLIT_36_1_1","SPLIT_60_2_2"):
        args.extra_angle=args.crank_teeth if args.crank_teeth is not None else args.gap_separation
        if not 1<=args.extra_angle<=180: parser.error("Invalid pattern parameter")
    if (args.pattern=="MULTI_ON_CAM")!=(args.cam_teeth is not None):
        parser.error("MULTI_ON_CAM requires --cam-teeth")
    if (args.pattern=="MEASURED_HOME")!=(args.home_gaps is not None):
        parser.error("MEASURED_HOME requires --home-gaps")
    if args.pattern=="MULTI_ON_CAM":
        if not 2<=args.cam_teeth<=180: parser.error("Expected 2..180 cam teeth")
        args.extra_angle=args.cam_teeth
    if args.pattern=="BMW_S14":
        if not 6<=args.crank_teeth<=180: parser.error("Expected 6..180 crank teeth")
        args.extra_angle=SOURCES.index(args.cam_input)*256+args.crank_teeth
    if args.pattern=="MEASURED_HOME":
        g=args.home_gaps
        if not (2<=len(g)<=4 and all(1<=n<=15 for n in g) and sum(g)%2==0 and
                all(g!=g[i:]+g[:i] for i in range(1,len(g)))):
            parser.error("Need 2..4 asymmetric gaps of 1..15 pitches with even sum")
        args.extra_angle=sum(n<<(4*i) for i,n in enumerate(g))
    if args.pattern=="HIGH_COMPRESSION":
        if not (6<=args.teeth<=180 and 1<=args.missing<=3 and args.teeth-args.missing>=5):
            parser.error("Use --teeth 6..180 --missing 1..3 with at least five physical teeth")
        args.extra_angle=args.missing*256+args.teeth
        args.teeth=args.missing=0
    if args.pattern:
        if args.trigger=="OFF" or args.teeth or args.missing or args.cam_wheel or args.falling or args.home_falling:
            parser.error("Profile defines wheel and edge polarity")
        ident = PATTERNS[args.pattern]
        if ident==187 and args.trigger not in ("VR1","VR2"):
            parser.error("Catalyst requires VR1 or VR2")
        if ident==190 and args.trigger in ("VR1","VR2"):
            parser.error("K12B requires D1-D6")
        if args.home == "OFF" and ident in DUAL:
            parser.error("This pattern requires --home for its second signal")
        if args.home != "OFF" and (ident not in DUAL | OPTIONAL_HOME or args.home == (args.trigger or "D1")):
            parser.error("Invalid secondary input")
        args.teeth, args.missing = PATTERNS[args.pattern], 255
    elif args.missing==255:
        parser.error("Use --pattern")
    if not args.trigger and (args.teeth or args.missing or args.home!="OFF" or args.cam_wheel or args.falling or args.home_falling):
        args.trigger="D1"
    if (args.save_tdc or args.use_saved_tdc) and not (args.pattern or args.teeth):
        parser.error("Select a wheel explicitly")
    with serial.Serial(args.port, 115200, timeout=2, write_timeout=2) as device:
        version, uid, counters = inspect(device)
        if args.wb_status or args.wb_save:
            import json
            if tuple(map(int,version.split(".")))<(0,1,50):parser.error("Requires firmware 0.1.50")
            rev,profile,values=wb_io(device,uid)
            if args.wb_save:
                with open(args.wb_save,encoding="utf8") as f:spec=json.load(f)
                if spec["uid"].upper()!=uid.upper():parser.error("ECU UID mismatch")
                edit=wb_pack(spec)
                ack=wb_io(device,uid,edit,rev)
                rev,profile,values=wb_io(device,uid)
                if ack[:2]!=(rev,edit) or profile!=edit:raise ValueError("WB01 readback failed")
            print(json.dumps(dict(uid=uid,revision=rev,configured=profile[:4]==b"WB01",**values)))
            raise SystemExit(0)
        if args.output_check:
            flags,mv,pads=output_check(device,uid)
            print("OBSERVATION ONLY - no connector/current feedback, no drive permission")
            print("Supply:",str(mv)+" mV" if mv else "unavailable or fault")
            for i,msg in enumerate(("Trigger activity","Timer busy","Engine profile missing","Pending changes")):
                if flags&(1<<i):print(msg)
            for (_,label,pad,j),state in zip(output_map(device,uid,12),pads):
                print(f"{label:5} {pad:5} J102/{j:2}  MCU={'HIGH' if state&1 else 'low'}  seen_high={bool(state&2)}  non_input={bool(state&4)}")
            raise SystemExit(0)
        if args.output_map:
            if tuple(map(int,version.split(".")))<(0,1,41):parser.error("Requires firmware 0.1.41")
            print("Proteus v0.7 defaults (read only, outputs inhibited)")
            print("Cylinder  Output  MCU    J102")
            for c,label,pad,j in output_map(device,uid,args.output_map):
                print(f"{c:8}  {label:6}  {pad:5}  {j:4}")
            raise SystemExit(0)
        if PATTERNS.get(args.pattern,0)>=187 and tuple(map(int,version.split("."))) < (0,1,33):
            parser.error("This profile requires firmware 0.1.33")
        if PATTERNS.get(args.pattern,0)==186 and tuple(map(int,version.split("."))) < (0,1,31):
            parser.error("This profile requires firmware 0.1.31")
        if PATTERNS.get(args.pattern,0)>=183 and tuple(map(int,version.split("."))) < (0,1,30):
            parser.error("This profile requires firmware 0.1.30")
        if PATTERNS.get(args.pattern,0)>=178 and tuple(map(int,version.split("."))) < (0,1,29):
            parser.error("This profile requires firmware 0.1.29")
        if PATTERNS.get(args.pattern,0)>=174 and tuple(map(int,version.split("."))) < (0,1,28):
            parser.error("This profile requires firmware 0.1.28")
        if PATTERNS.get(args.pattern,0)>=170 and tuple(map(int,version.split("."))) < (0,1,27):
            parser.error("This profile requires firmware 0.1.27")
        if PATTERNS.get(args.pattern,0)>=166 and tuple(map(int,version.split("."))) < (0,1,26):
            parser.error("This profile requires firmware 0.1.26")
        if PATTERNS.get(args.pattern,0)>=162 and tuple(map(int,version.split("."))) < (0,1,25):
            parser.error("This profile requires firmware 0.1.25")
        if PATTERNS.get(args.pattern,0)>=158 and tuple(map(int,version.split("."))) < (0,1,24):
            parser.error("This profile requires firmware 0.1.24")
        if PATTERNS.get(args.pattern,0)>=154 and tuple(map(int,version.split("."))) < (0,1,23):
            parser.error("This profile requires firmware 0.1.23")
        if PATTERNS.get(args.pattern,0)>=150 and tuple(map(int,version.split("."))) < (0,1,22):
            parser.error("This profile requires firmware 0.1.22")
        if PATTERNS.get(args.pattern,0)>=148 and tuple(map(int,version.split("."))) < (0,1,21):
            parser.error("This profile requires firmware 0.1.21")
        if PATTERNS.get(args.pattern,0)>=144 and tuple(map(int,version.split("."))) < (0,1,20):
            parser.error("This profile requires firmware 0.1.20")
        if PATTERNS.get(args.pattern,0)>=140 and tuple(map(int,version.split("."))) < (0,1,19):
            parser.error("This profile requires firmware 0.1.19")
        if PATTERNS.get(args.pattern,0)>=135 and tuple(map(int,version.split("."))) < (0,1,18):
            parser.error("This profile requires firmware 0.1.18")
        if PATTERNS.get(args.pattern,0)>=129 and tuple(map(int,version.split("."))) < (0,1,17):
            parser.error("Multitooth extensions require 0.1.17")
        if args.pattern=="ALTERNATING_TRIG_HOME" and tuple(map(int,version.split("."))) < (0,1,16):
            parser.error("Alternating Trig/Home requires firmware 0.1.16")
        if (args.pattern or args.use_saved_tdc or args.first_tooth_btdc is not None) and tuple(map(int,version.split("."))) < (0,1,15):
            parser.error("Patterns and TDC require 0.1.15 or later")
        print("Proteus F427 v0.7", version, uid)
        if tuple(map(int, version.split("."))) >= (0,1,8):
            print("Snapshot ms, raw ADC counts, logic levels and barometer:", read_inputs(device))
        if tuple(map(int, version.split("."))) >= (0,1,9):
            print("Calibrated snapshot:", read_calibration(device))
        if args.continuous_test and tuple(map(int,version.split(".")))<(0,1,39):parser.error("Requires firmware 0.1.39")
        if preview is not None and preview.get("stored_maps") and tuple(map(int,version.split(".")))<(0,1,48):parser.error("Stored maps require firmware 0.1.48")
        if preview is not None and map_data(preview) and tuple(map(int,version.split(".")))<(0,1,46):parser.error("Extended maps require firmware 0.1.47")
        if preview is not None and "sensors" in preview and tuple(map(int,version.split(".")))<(0,1,45):parser.error("Live inputs require firmware 0.1.45")
        if args.timer_test and tuple(map(int,version.split(".")))<(0,1,38):parser.error("Requires firmware 0.1.38")
        if preview is not None and tuple(map(int,version.split(".")))<(0,1,37):parser.error("Requires firmware 0.1.37")
        if args.firing_order and tuple(map(int,version.split(".")))<(0,1,35):parser.error("Requires firmware 0.1.35")
        if tuple(map(int, version.split("."))) >= (0,1,10):
            import time
            print(trigger_status(device, args))
            if args.save_tdc or args.use_saved_tdc:
                revision,record=calibration(device,uid)
                if args.save_tdc:
                    value=args.key+struct.pack(">HBB",args.first_tooth_btdc,args.flip_cycle,1)
                    revision,record=calibration(device,uid,revision,value)
                    if record!=value or calibration(device,uid)!=(revision,value):
                        raise ValueError("Calibration readback failed")
                if record[:8]!=args.key or record[11]!=1:
                    raise ValueError("No matching TDC calibration")
                print("TDC revision",revision,"BTDC",int.from_bytes(record[8:10],"big")/10,"flip",record[10])
                args.first_tooth_btdc,args.flip_cycle=65535,False
            args.trigger = None
            for _ in range(5):
                time.sleep(.2)
                print(trigger_status(device, args))
                if args.first_tooth_btdc is not None:
                    print(tdc_status(device,args.first_tooth_btdc,args.flip_cycle))
                    if args.firing_order:
                        def query(mode):
                            return cylinder_status(device,uid,record,args.firing_order,args.stroke,args.tdc_cdeg,preview,mode)
                        if not args.timer_test:print(query(0))
                        else:
                            if args.continuous_test:
                                result=query(3)
                                print(result)
                                if result["sync_state"]!=2:continue
                                try:
                                    for attempt in range(100):
                                        time.sleep(.05)
                                        result=query(2)
                                        if attempt%10==0 or result["timer"]!="running":print(result)
                                        if result["timer"]!="running":break
                                finally:
                                    print(query(4))
                                break
                            result=query(1)
                            print(result)
                            if result["sync_state"]!=2:continue
                            for attempt in range(100):
                                if result["timer"]!="running":break
                                time.sleep(.05)
                                result=query(2)
                            print(result)
                            break
        print("Uptime ms: %d  Queries: %d  CRC errors: %d" % counters)
