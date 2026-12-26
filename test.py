import ctypes as c
import pathlib, subprocess, struct, zlib
subprocess.run(["cc","-Wall","-Wextra","-Werror","-fPIC","-shared","src/identity.c","config/engine.c","config/maps.c","-o","identity.so"],check=True)
lib=c.CDLL(str(pathlib.Path("identity.so").resolve()))
state=c.create_string_buffer(128)
response=c.create_string_buffer(38)
uid=bytes(range(12))
def frame(data):
    return struct.pack(">H",len(data))+data+struct.pack(">I",zlib.crc32(data))
def feed(data):
    replies=[]
    for b in data:
        if lib.identity_feed(state,b,uid,response):
            replies.append(response.raw)
    return replies
request=frame(b"TUNUINO?")
body=bytes([0])+b"TUNUINO"+bytes([1,1,1,0,7,0,1,63])+b'TN01'+uid
expected=frame(body)
for i in range(len(request)):
    bad=bytearray(request)
    bad[i]^=1
    assert not feed(bad)
assert not feed(frame(b"UNKNOWN?")+request[:5])
assert feed(request[5:]+request)==[expected,expected]
print("PASS: framed Tunuino identity, CRC32, UID, noise, fragmentation and consecutive packets")

subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror","-Isrc","tests/status.c","src/identity.c","config/engine.c","config/maps.c","-o","test-status"],check=True)
subprocess.run(["./test-status"],check=True)

info=frame(b"TNINFO01")
assert not feed(info[:-1]+bytes([info[-1]^1]))
assert feed(info+request)==[frame(b"TNINFO01"+bytes(6)+bytes([15])+bytes(5)+uid),expected]
print("PASS: metadata framing, integrity and legacy request recovery")

from tools.bench_status import inspect as inspect_board
class BenchPort:
    def write(self, data):
        self.packet, = feed(data)
    def read(self, size):
        assert size == len(self.packet)
        return self.packet

state=c.create_string_buffer(128)
stat=frame(b"TNSTAT01")
assert not feed(stat[:7])
assert feed(stat[7:])==[frame(b"TNSTAT01"+struct.pack(">III",0,1,0)+uid)]
for i in range(len(stat)):
    bad=bytearray(stat)
    bad[i]^=1
    assert not feed(bad)
assert inspect_board(BenchPort())==("0.1.63",uid.hex().upper(),(0,3,4))
assert feed(info+request)==[frame(b"TNINFO01"+bytes(6)+bytes([15])+bytes(5)+uid),expected]
print("PASS: TNSTAT01 counters, damaged frames, UID and bench client")

import urllib.request, hmac
for filename in ('sha256.c','sha256.h'):
    import time
    for attempt in range(5):
        try:
            urllib.request.urlretrieve('https://raw.githubusercontent.com/B-Con/crypto-algorithms/cfbde48414baacf51fc7c74f275190881f037d32/'+filename,filename)
            break
        except OSError:
            if attempt==4:raise
            time.sleep(2**attempt)
subprocess.run(["cc","-Wall","-Wextra","-Werror","-fPIC","-shared","-I.","sha256.c","-Inotes","-Iboot","notes/notes.c","config/engine.c","config/maps.c","config/schedule.c","inputs/timed.c","tests/notes.c","boot/package.c","-o","notes.so"],check=True)
notes=c.CDLL(str(pathlib.Path("notes.so").resolve()))
notes.setup()
tick=0
def exchange(data):
    global tick
    out=c.create_string_buffer(2062)
    for b in data:
        tick+=1
        result=notes.note_feed(b,tick//20,uid,out)
    return result,out
def note(seq=None,text=b'',serial=uid,bad=False,fail=False):
    data=frame((b'TNREAD01' if seq is None else b'TNWRITE1')+serial+struct.pack('<I',seq or 0)+text.ljust(2032,b'\0'))
    if bad: data=data[:-1]+bytes([data[-1]^1])
    result,out=exchange(data)
    if bad or serial!=uid:
        assert result==-1
        return
    assert result==2 and frame(out.raw[2:-4])==out.raw and out.raw[10:22]==uid
    assert out.raw[2:10]==(b'TNERROR1' if fail else b'TNNOTE01')
    return struct.unpack_from('<I',out.raw,22)[0],out.raw[26:-4].rstrip(b'\0')
assert note()==(0,b'')
s='Motor äç\r\n123'.encode()
note(0,s,bad=True)
note(0,s,serial=bytes(12))
assert note(0,s)==(1,s)
notes.note_reset()
assert note()==(1,s) and note(1,s)==(1,s)
note(0,b'stale',fail=True)
flag=c.c_int.in_dll(notes,'interrupted')
flag.value=1
note(1,b'loss',fail=True)
flag.value=0
assert note()==(1,s)
for i in range(1,270):
    msg=str(i).encode()
    assert note(i,msg)==(i+1,msg)
assert note(270,b'x'*2031)==(271,b'x'*2031)
assert note(271)==(272,b'')
notes.foreign()
note(272,b'forbidden',fail=True)
print('PASS: notes UTF-8, UID, stale edit, CRC, interrupted write, rotations, clear and foreign data')

notes.setup()
key=bytes(range(32))
def policy(cmd=b'TNLOCK01',seq=0,payload=b'',fail=False):
    data=frame(cmd+uid+struct.pack('<I',seq)+payload.ljust(2032,b'\0'))
    result,out=exchange(data)
    assert result==2 and frame(out.raw[2:-4])==out.raw and key not in out.raw
    assert out.raw[2:10]==(b'TNERROR1' if fail else b'TNPOLI01')
    return out.raw[2:-4]
assert note(0,b'private')==(1,b'private')
config=b'\1\4'+bytes(16)+b'name'.ljust(64,b'\0')+b'contact'.ljust(128,b'\0')+key
assert policy(b'TNSETL01',0,config)[234]==1
notes.note_reset()
note(fail=True)
note(1,b'blocked',fail=True)
policy(b'TNSETL01',1,fail=True)
policy(b'TNMASK01',1,fail=True)
policy(b'TNAUTH01',1,bytes(32),True)
challenge=policy()[235:251]
proof=hmac.digest(key,challenge+b'TNAUTH01'+uid+struct.pack('<I',1),'sha256')
assert policy(b'TNAUTH01',1,proof)[234]==1
assert note()==(1,b'private')
notes.note_reset()
policy()
policy(b'TNAUTH01',1,proof,True)
challenge=policy()[235:251]
policy(b'TNAUTH01',1,hmac.digest(key,challenge+b'TNAUTH01'+uid+struct.pack('<I',1),'sha256'))
policy(b'TNMASK01',1,b'\0\3')
policy(b'TNSETL01',1,fail=True)
policy(b'TNSETL01',2)
notes.note_reset()
assert policy()[24]==0 and note()==(1,b'private')
notes.unknown_policy()
policy(fail=True)
note(fail=True)
print('PASS: password, reset, replay, protected notes, revisions, removal, foreign sectors')

subprocess.run(["cc","-Wall","-Wextra","-Werror","-std=c11","config/rev_limit.c","tests/rev_limit.c","-o","test-rev"],check=True)
subprocess.run(["./test-rev"],check=True)

subprocess.run(["cc","-Wall","-Wextra","-Werror","-std=c11","config/boost_cut.c","tests/boost_cut.c","-o","test-boost"],check=True)
subprocess.run(["./test-boost"],check=True)

subprocess.run(["cc","-Wall","-Wextra","-Werror","-std=c11","config/lean_cut.c","tests/lean_cut.c","-o","test-lean"],check=True)
subprocess.run(["./test-lean"],check=True)

subprocess.run(["cc","-Wall","-Wextra","-Werror","-std=c11","config/egt.c","tests/egt.c","-o","test-egt"],check=True)
subprocess.run(["./test-egt"],check=True)

subprocess.run(["cc","-Wall","-Wextra","-Werror","-std=c11","config/warnings.c","config/egt.c","tests/warnings.c","-o","test-warnings"],check=True)
subprocess.run(["./test-warnings"],check=True)

subprocess.run(["cc","-Wall","-Wextra","-Werror","-std=c11","-fsanitize=undefined","-fno-sanitize-recover=all","config/engine.c","config/maps.c","tests/maps.c","-o","test-maps"],check=True)
subprocess.run(["./test-maps"],check=True)
core=frame(b"TNCORE01")
assert not feed(core[:-1]+bytes([core[-1]^1]))
assert feed(core+request)==[frame(b"TNCORE01"+struct.pack(">III",63,63,0)+uid),expected]
print("PASS: core self-test USB, bad CRC recovery and identity")

from tools.bench_status import read_inputs
subprocess.run(["cc","-Wall","-Wextra","-Werror","-std=c11","tests/inputs.c","src/identity.c","config/engine.c","config/maps.c","-o","test-inputs"],check=True)
subprocess.run(["./test-inputs"],check=True)
stamp, values = read_inputs(BenchPort())
assert stamp == 0 and len(values)==29 and all(v is None for v in values.values())
for cmd in (b"TNINPUT0", b"TNINPUT1", b"TNINPUT2"):
    data = frame(cmd)
    assert not feed(data[:-1]+bytes([data[-1]^1]))
    assert feed(request)==[expected]
print("PASS: input tool, absent samples, CRC and identity")

from tools.bench_status import read_calibration
subprocess.run(["cc","-Wall","-Wextra","-Werror","-std=c11","-fsanitize=undefined","-fno-sanitize-recover=all","tests/calibration.c","inputs/calibration.c","src/identity.c","config/engine.c","config/maps.c","-o","test-calibration"],check=True)
subprocess.run(["./test-calibration"],check=True)
stamp, values = read_calibration(BenchPort())
assert stamp==0 and values["AT1_ohm"]=="missing" and values["supply_faults"]==["PG unknown"]
assert not feed(frame(b"TNCAL006"))
for i in range(6):
    data=frame(f"TNCAL00{i}".encode())
    assert not feed(data[:-1]+bytes([data[-1]^1]))
    assert feed(request)==[expected]
print("PASS: calibrated snapshot client and frame recovery")

subprocess.run(["cc","-Wall","-Wextra","-Werror","-std=c11","-fsanitize=undefined","-fno-sanitize-recover=all","tests/trigger.c","inputs/trigger.c","-o","test-trigger"],check=True)
subprocess.run(["./test-trigger"],check=True)
from tools.bench_status import trigger_status
from types import SimpleNamespace
assert not trigger_status(BenchPort(), SimpleNamespace(trigger=None))["crank_sync"]
for cmd in (b"TNRPM001", b"TNTR"+bytes([1,0,60,2])):
    packet=frame(cmd)
    assert not feed(packet[:-1]+bytes([packet[-1]^1]))
    assert feed(request)==[expected]
print("PASS: trigger query, CRC and identity")

from tools.bench_status import tdc_status, angle10
assert angle10("90.1")==901
assert tdc_status(BenchPort(),900,False)=="No synchronized reference"
for cmd in (b"TNTD"+bytes([3,132,0,0]),b"TNEX"+bytes([1,114,0,90])):
    packet=frame(cmd)
    assert not feed(packet[:-1]+bytes([packet[-1]^1]))
    assert feed(request)==[expected]
print("PASS: TDC and extra tooth CRC")

notes.setup()
notes.note_reset()
key=b'TNTR'+bytes([1,0,60,2])
notes.tdc_select(key)
def tdc_io(seq=0,val=None,fail=False):
    data=frame((b'TNTDGET1' if val is None else b'TNTDPUT1')+uid+struct.pack('<I',seq)+(val or b'').ljust(2032,b'\0'))
    result,out=exchange(data)
    assert result==2 and frame(out.raw[2:-4])==out.raw
    assert out.raw[2:10]==(b'TNERROR1' if fail else b'TNNOTE01')
    return struct.unpack_from('<I',out.raw,22)[0],out.raw[26:38]
def cal(angle): return key+struct.pack(">HBB",angle,1,1)
assert tdc_io()[0]==0
tdc_io(0,cal(7200),True)
busy=c.c_int.in_dll(notes,'busy_tdc')
busy.value=1
tdc_io(0,cal(900),True)
busy.value=0
assert tdc_io(0,cal(900))==(1,cal(900))
assert tdc_io(1,cal(900))==(1,cal(900))
tdc_io(0,cal(901),True)
flag.value=1
tdc_io(1,cal(901),True)
flag.value=0
notes.note_reset()
notes.tdc_select(key)
assert tdc_io()==(1,cal(900))
a=c.c_uint()
b=c.c_uint()
assert notes.tdc_saved(c.byref(a),c.byref(b)) and (a.value,b.value)==(900,1)
from tools.bench_status import cylinder_status
class CylinderPort:
    def write(self,data):
        state,reply=exchange(data)
        assert state==2
        self.packet=reply.raw
    def read(self,count):return self.packet
from tools.bench_status import output_map
notes.fake_edge(0,0,0)
for size in range(1,13):
    mapping=output_map(CylinderPort(),uid.hex(),size)
    assert len(mapping)==2*size
    assert [row[3] for row in mapping]==[3,35,15,34,4,22,16,33,5,32,6,31,7,30,19,29,8,28,20,27,9,26,21,25][:2*size]
assert mapping[4:6]==[(3,"LS3","PG10",4),(3,"IGN3","PC9",22)]
print("PASS: output routing 1-12 cylinders, no sync, all J102 positions")
def cy(angle,phase=1,sync=1,order=[1,3,4,2],stroke=4,angles=None):
    notes.fake_edge(angle,phase,sync)
    return cylinder_status(CylinderPort(),uid.hex(),cal(900),order,stroke,angles)
assert cy(4500)["previous_tdc"]==1 and cy(900)["previous_tdc"]==4
assert cy(4499)["next_tdc"]==1 and cy(4499)["deg_until"]==0.1
assert cy(0,0)=="720 degree phase required" and cy(0,1,0)=="No synchronized edge"
assert cy(900,0,1,[1,2],2)["previous_tdc"]==1
assert cy(0,1,1,[1,2],4,[0,27000])["previous_tdc"]==2
for n in range(1,13):
    order=list(range(1,n+1))
    for j in range(n):
        assert cy((4500+(7200*j+n-1)//n)%7200,1,1,order)["previous_tdc"]==j+1
print("PASS: saved TDC cylinder order, 1-12, odd fire, two stroke, 360 flip, phase loss")
cfg=dict(displacement_cc=2000,map_pa=100000,iat_kelvin=300,stoich_milli=14700,
         flow_cc_min=500,density_mg_ml=750,dead_us=800,dwell_us=3000,
         injection_btdc_cdeg=36000,reference="start",rpm_axis=[500,1500],
         map_axis_pa=[50000,150000],ve_milli=[700,900,1100,1300],
         lambda_milli=[1000]*4,advance_cdeg=[1200]*4)
def preview(order=[1,3,4,2],**changes):
    return cylinder_status(CylinderPort(),uid.hex(),cal(900),order,4,None,dict(cfg,**changes))
notes.fake_edge(4500,1,1)
plan=preview()
pulse=round(100000*500/(287.05*300)/14.7*60000000/500/750)+800
assert plan["period_us"]==120000 and plan["pulse_us"]==pulse,plan
# Real electrical channels, separate from the simulated request.
sensor_cfg=dict(map_av=1,iat_at=1,map_rail=1,map_mv_pa=[[500,50000],[4500,150000]],
                iat_ohm_mk=[[1000,320000],[3000,280000]],
                dead_mv_us=[[10000,1000],[14000,600]],dwell_mv_us=[[10000,4000],[14000,2000]])
live_cfg={k:v for k,v in cfg.items() if k not in ("map_pa","iat_kelvin","dead_us","dwell_us")}
live_cfg["sensors"]=sensor_cfg
report=(c.c_uint32*26)()
report[0]=100
report[1]=1|(1<<11)|(1<<15)
report[7],report[18],report[22]=2500,2000,12000
notes.schedule_sample.argtypes=[c.c_void_p,c.c_uint32]
notes.schedule_sample.restype=None
notes.schedule_sample(report,101)
def real(**updates):
    return cylinder_status(CylinderPort(),uid.hex(),cal(900),[1,3,4,2],4,None,dict(live_cfg,**updates))
assert real()==plan
def surface(nx,ny,value):
    return dict(rpm_axis=[100*i for i in range(nx)],map_axis_pa=[10000*i for i in range(ny)],values=[value]*(nx*ny))
for dims in [((16,11),(15,12),(15,11)),((20,20),)*3]:
    tables={name:surface(*shape,v) for name,shape,v in zip(("ve_milli","lambda_milli","advance_cdeg"),dims,(1000,1000,1200))}
    assert real(maps=tables)==plan
    assert preview(maps=tables)==plan
tables["ve_milli"]["values"][10*20+10]=1150
assert real(maps=tables)==preview(ve_milli=[1150]*4)
tables["advance_cdeg"]["values"][-1]=36001
try:real(maps=tables)
except ValueError:pass
else:raise AssertionError("invalid last map cell")
from tools.bench_status import map_data
blob=map_data(dict(cfg,maps=tables))
def chunk(offset,crc):
    body=b"TNMAPUT1"+uid+struct.pack(">III",len(blob),offset,crc)+blob[offset:offset+2000]
    return exchange(frame(body.ljust(2056,b"\0")))[1].raw[2:10]
assert chunk(0,123)==b"TNMAPOK1"
assert chunk(4000,123)==b"TNERROR1"
for offset in range(2000,len(blob),2000):
    assert chunk(offset,123)==(b"TNERROR1" if offset+2000>=len(blob) else b"TNMAPOK1")
assert real()==plan
# Exercise both validators separately, including valid-CRC packets that
# fit in the aggregate bank but exceed a single axis limit.
for nx,ny in ((21,1),(1,21)):
    for name in tables:
        bad={k:surface(1,1,1000) for k in tables}
        bad[name]=surface(nx,ny,1000)
        try:map_data(dict(maps=bad))
        except ValueError:pass
        else:raise AssertionError(("host accepted",nx,ny,name))
        words=[]
        for m in bad.values():
            x,y=m["rpm_axis"],m["map_axis_pa"]
            words.extend([len(x),len(y)]+x+y+m["values"])
        blob=struct.pack(">%di"%len(words),*words)
        assert chunk(0,zlib.crc32(blob))==b"TNERROR1"
print("PASS: 21 columns or rows rejected for each map by host and firmware")
print("PASS: independent VE 16x11, lambda 15x12, ignition 15x11, 20x20, cell lookup, invalid final cell, order and CRC")
report[7]=3500
assert real()==preview(map_pa=125000)
report[18]=1000
report[22]=14000
assert real()==preview(map_pa=125000,iat_kelvin=320,dead_us=600,dwell_us=2000)
assert real(advance_cdeg=[-600]*4)["events"]!=real()["events"]
assert real(lambda_milli=[1200]*4)["pulse_us"]<real()["pulse_us"]
for index,value in [(0,0),(1,0),(6,1),(7,4999),(18,999),(22,16000),(4,1)]:
    old=report[index];report[index]=value
    if index==0:notes.schedule_sample(report,501)
    try:real()
    except ValueError:pass
    else:raise AssertionError(("live sensor failure accepted",index))
    report[index]=old;notes.schedule_sample(report,101)
notes.schedule_sample(None,0)
print("PASS: live SD01, MAP/IAT, voltage compensation, maps, stale and invalid sensors")
ev=plan["events"]
assert len(ev)==16 and ev==sorted(ev,key=lambda item:item[0])
assert (115000,1,"dwell_start") in ev and (118000,1,"spark") in ev
assert (60000,1,"injector_open") in ev and (60000+pulse,1,"injector_close") in ev
assert (60000,1,"injector_close") in preview(reference="end")["events"]
assert (60000-(pulse+1)//2,1,"injector_open") in preview(reference="center")["events"]
assert (121000,1,"spark") in preview(advance_cdeg=[-600]*4)["events"]
assert len(preview(list(range(1,13)))["events"])==48
for bad in (dict(dead_us=120000),dict(dwell_us=0),dict(flow_cc_min=1),dict(lambda_milli=[0]*4)):
    try:preview(**bad)
    except ValueError:pass
    else:raise AssertionError(bad)
sim=c.c_uint32.in_dll(notes,"sim_now")
target=c.c_uint32.in_dll(notes,"sim_compare")
def timer(mode,**changes):
    return cylinder_status(CylinderPort(),uid.hex(),cal(900),[1,3,4,2],4,None,dict(cfg,**changes),mode)
sim.value=0
assert timer(1)["timer"]=="running"
try:timer(1)
except ValueError:pass
else:raise AssertionError("running plan replaced")
sim.value=target.value+101
notes.TIM2_IRQHandler()
assert timer(2)["timer"]=="late"
sim.value=0
assert timer(1)["timer"]=="running"
notes.timed_cancel()
assert timer(2)["timer"]=="sync_lost"
notes.sim_anchor()
for base in (0xfffff000,):
    sim.value=base
    assert timer(1,advance_cdeg=[0]*4)["timer"]=="running"
    times=[]
    for step in range(16):
        times.append((target.value-base)&0xffffffff)
        sim.value=target.value+3
        notes.TIM2_IRQHandler()
        status=timer(2)
        if status["timer"]!="running":break
    assert status==dict(timer="done",executed=16,total=16,max_late_us=3,sync_state=2),status
    assert times==sorted(times) and len(times)<16 and 120000 in times,times
print("PASS: TIM2 simulated rollover, simultaneous events, cancellation, busy and latency")
pins=c.c_uint32.in_dll(notes,"sim_pins")
def tooth(t,n,rpm=1000,phase=1):
    sim.value=t
    notes.sim_tooth(t,(4500+60*n)%7200,rpm,phase)
def advance_clock(t):
    while target.value and target.value<=t:
        sim.value=target.value
        notes.TIM2_IRQHandler()
    sim.value=t
tooth(0,0)
assert timer(3)["timer"]=="running"
for n in range(1,361):
    advance_clock(1000*n)
    tooth(1000*n,n)
status=timer(2)
assert status["timer"]=="running" and status["teeth"]==361 and status["events"]==47,status
for n in range(1,121):
    t=360000+990*n
    advance_clock(t)
    tooth(t,n,1010)
assert timer(2)["timer"]=="running"
tooth(t+1,121,1010,0)
assert pins.value==0 and timer(2)["timer"]=="sync_lost"
tooth(500000,0)
assert timer(3)["timer"]=="running"
advance_clock(520000)
assert timer(2)["timer"]=="sync_lost" and not pins.value
tooth(540000,0)
assert timer(3)["timer"]=="running"
for n in range(1,56):
    advance_clock(540000+n*1000)
    tooth(540000+n*1000,n)
    if pins.value:break
assert pins.value
notes.note_reset()
assert not pins.value and not target.value and not notes.timed_busy()
print("PASS: session reset cancels continuous diagnostic while active")
tooth(600000,0)
assert timer(3)["timer"]=="running"
for n in range(1,502):
    advance_clock(600000+n*1000)
    tooth(600000+n*1000,n)
assert timer(2)["timer"]=="sync_lost" and not pins.value
subprocess.run(["cc","-Wall","-Wextra","-Werror","tests/pg_clock.c","-o","test-pg-clock"],check=True)
subprocess.run(["./test-pg-clock"],check=True)
print("PASS: PG clock ownership, RTC, MCO, timeout and backup protection")
subprocess.run(["cc","-Wall","-Wextra","-Werror","-fsanitize=undefined","-fno-sanitize-recover=all","tests/gpio.c","-o","test-gpio"],check=True)
subprocess.run(["./test-gpio"],check=True)
print("PASS: GPIO model 24 pins, startup, conflict, high latch, shutdown and diagnostic isolation")
print("PASS: continuous TIM2 cycles, speed variation, phase loss, edge and lease timeout")
notes.fake_edge(4500,0,1)
assert preview()=="720 degree phase required"
notes.fake_edge(4500,1,0)
assert preview()=="No synchronized edge"
print("PASS: schedule interpolation, timing, wrap, invalid inputs, loss of sync and phase")
notes.tdc_select(b'TNTR'+bytes([2,0,60,2]))
tdc_io()
assert not notes.tdc_saved(c.byref(a),c.byref(b))
notes.tdc_select(key)
for i in range(1,132):
    assert tdc_io(i,cal(i))==(i+1,cal(i))
assert note()==(0,b'')
def outputs_io(seq=0,val=None,fail=False):
    data=frame((b'TNOCGET1' if val is None else b'TNOCPUT1')+uid+struct.pack('<I',seq)+(val or b'').ljust(2032,bytes(1)))
    result,out=exchange(data)
    assert result==2 and frame(out.raw[2:-4])==out.raw
    assert out.raw[2:10]==(b'TNERROR1' if fail else b'TNOCLIN1')
    assert not any(out.raw[118:-4])
    return struct.unpack_from('<I',out.raw,22)[0],out.raw[26:118]
oc=b'OC01'+bytes(range(32))+bytes([221]*44+[220]*12)
profile=b'OM01'+bytes([7,5,12,1,2,2,16,3])
def modes_io(seq=0,val=None,fail=False):
    request=(b'TNOMGET1' if val is None else b'TNOMPUT1')+uid+struct.pack('<I',seq)+(val or b'').ljust(2032,bytes(1))
    result,out=exchange(frame(request))
    assert result==2 and frame(out.raw[2:-4])==out.raw
    assert out.raw[2:10]==(b'TNERROR1' if fail else b'TNOMLIN1')
    if not fail:
        assert out.raw[26:38]==profile and not any(out.raw[39:-4])
        return struct.unpack_from('<I',out.raw,22)[0],out.raw[38]
assert modes_io()==(132,0)
assert outputs_io()==(132,bytes(92))
busy.value=1
outputs_io(132,oc,True)
busy.value=0
outputs_io(132,oc[:-1]+bytes([221]),True)
assert outputs_io(132,oc)==(133,oc)
assert outputs_io(133,oc)==(133,oc)
outputs_io(132,oc,True)
flag.value=1
outputs_io(133,oc[:-1]+bytes([0]),True)
flag.value=0
notes.note_reset()
assert outputs_io()==(133,oc) and tdc_io()==(133,cal(131))
for n in range(133,266):assert tdc_io(n,cal(n))==(n+1,cal(n))
assert outputs_io()==(266,oc) and modes_io()==(266,1)
assert modes_io(266,profile)==(266,1)
modes_io(265,profile,True)
for i in range(len(profile)):
    bad=bytearray(profile);bad[i]^=1
    modes_io(266,bytes(bad),True)
assert tdc_io()==(266,cal(265)) and outputs_io()==(266,oc)
print("PASS: output config persistence, stale/busy, idempotency, torn write, TDC isolation and rollover")
notes.foreign_tdc()
tdc_io(fail=True)
print("PASS: TDC journal, idle, revision, reboot, torn write, rollover, foreign flash")

notes.setup()
notes.note_reset()
busy.value=1
modes_io(0,profile,True)
busy.value=0
flag.value=1
modes_io(0,profile,True)
flag.value=0
assert modes_io()==(0,0)
assert modes_io(0,profile)==(1,1)
notes.note_reset()
assert modes_io()==(1,1) and outputs_io()==(1,bytes(92)) and tdc_io()==(1,bytes(12))
print("PASS: output modes profile restrictions, idle, interrupted write, restart and isolation")

def alt_io(seq=0,val=None,fail=False):
    request=(b'TNALGET1' if val is None else b'TNALPUT1')+uid+struct.pack('<I',seq)+(val or b'').ljust(2032,bytes(1))
    result,out=exchange(frame(request))
    assert result==2 and frame(out.raw[2:-4])==out.raw
    assert out.raw[2:10]==(b'TNERROR1' if fail else b'TNALLIN1')
    assert not any(out.raw[1941:-4])
    return struct.unpack_from('<I',out.raw,22)[0],out.raw[26:1941]
def alt_table(v):
    return bytes([2,1,1,1,3])+b'RPM'+struct.pack('<qq',0,2000000000)+bytes(18)+struct.pack('<BHH',1,v,v+1)
alt=b'AL01'+struct.pack('<B6H',15,1420,1000,200,200,100,900)+alt_table(1420)+alt_table(900)
assert alt_io()==(1,bytes(1915))
busy.value=1
alt_io(1,alt,True)
busy.value=0
for pos,val in [(4,16),(7,0),(13,255),(17,0),(17,65),(18,64),(len(alt)-1,255)]:
    bad=bytearray(alt);bad[pos]=val
    if pos==7:bad[8]=0
    if pos==13:bad[14]=255
    alt_io(1,bad,True)
flag.value=1
alt_io(1,alt,True)
flag.value=0
assert alt_io()==(1,bytes(1915))
expected=alt.ljust(1915,bytes(1))
assert alt_io(1,alt)==(2,expected) and alt_io(2,alt)==(2,expected)
alt_io(1,alt,True)
notes.note_reset()
assert outputs_io(2,oc)==(3,oc)
notes.tdc_select(key)
assert tdc_io(3,cal(900))==(4,cal(900))
assert alt_io()==(4,expected) and modes_io()==(4,1)
fixed=alt[:4]+bytes([0])+alt[5:]
assert alt_io(4,fixed)==(5,fixed.ljust(1915,bytes(1)))
assert outputs_io()==(5,oc) and tdc_io()==(5,cal(900))
print("PASS: alternator fixed/table, malformed packets, interruption, revision, TDC/OC/OM isolation")
# F11 packets with TRIGGER on D1 and CAM/HOME on D2.
for first,second,profile in [(1,2,128),(2,1,3),(2,1,36)]:
    notes.setup()
    notes.note_reset()
    key=b'TNTR'+bytes([first,second,profile,255])
    payload=key+struct.pack(">HBB",901,0,1)
    notes.tdc_select(key)
    assert tdc_io(0,payload)==(1,payload)
    notes.note_reset()
    notes.tdc_select(key)
    assert tdc_io()==(1,payload)
    assert notes.tdc_saved(c.byref(a),c.byref(b)) and (a.value,b.value)==(901,0)
    notes.tdc_select(b'TNTR'+bytes([second,first,profile,255]))
    assert not notes.tdc_saved(c.byref(a),c.byref(b))
print("PASS: F11 alternating, Mazda NA and EJ20 TDC storage, reboot and mismatched channels")

def tm(i,rev=0,table=None,fail=False):
    data=(b'TNTMGET1' if table is None else b'TNTMPUT1')+uid+struct.pack('<IB',rev,i)+(table or b'').ljust(2031,bytes(1))
    result,out=exchange(frame(data))
    assert result==2 and frame(out.raw[2:-4])==out.raw
    assert out.raw[2:10]==(b'TNERROR1' if fail else b'TNTMLIN1'),(i,rev,out.raw[2:10])
    if not fail:
        assert out.raw[26]==i
        return struct.unpack_from('<I',out.raw,22)[0],out.raw[27:-4]
def plane(nx,ny,v):
    a=[nx,ny]+[i*500 for i in range(nx)]+[i*10000 for i in range(ny)]+[v]*(nx*ny)
    return struct.pack('>%di'%len(a),*a).ljust(2031,bytes(1))
notes.setup()
notes.note_reset()
notes.tdc_select(key)
assert tdc_io(0,cal(900))[0]==1
assert outputs_io(1,oc)[0]==2
assert alt_io(2,alt)[0]==3
assert tm(0)==(3,bytes(2031))
planes=[plane(20,20,1000),plane(15,12,1000),plane(15,11,1200)]
for i,p in enumerate(planes):
    assert tm(i,3+i,p)==(4+i,p)
    assert tm(i,4+i,p)==(4+i,p)
tm(1,5,planes[1],True)
tm(0,6,plane(21,1,900),True)
busy.value=1
tm(2,6,planes[2],True)
busy.value=0
flag.value=1
tm(1,6,plane(3,4,900),True)
flag.value=0
notes.note_reset()
assert tm(1)==(6,planes[1])
for seq in range(6,45):
    planes[2]=plane(15,11,1200+seq)
    assert tm(2,seq,planes[2])==(seq+1,planes[2])
assert outputs_io()==(45,oc) and alt_io()==(45,expected)
assert tm(2,45,plane(15,11,1200))[0]==46
planes[2]=plane(15,11,1200)
assert alt_io(46,fixed)[0]==47
notes.note_reset()
for i,p in enumerate(planes):assert tm(i)==(47,p)
notes.tdc_select(key)
assert tdc_io()==(47,cal(900))
notes.fake_edge(4500,1,1)
stored={k:v for k,v in cfg.items() if k not in ('rpm_axis','map_axis_pa','ve_milli','lambda_milli','advance_cdeg')}
stored['stored_maps']=True
assert cylinder_status(CylinderPort(),uid.hex(),cal(900),[1,3,4,2],4,None,stored)==plan
print("PASS: stored maps, schedule reload, idle, stale, limits, interrupted commit, sector rotation, companion settings")

def auto_report():
    result,out=exchange(frame((b"TNATGET1"+uid).ljust(2056,bytes(1))))
    assert result==2 and frame(out.raw[2:-4])==out.raw and out.raw[2:10]==b'TNATLIN1'
    assert out.raw[66:70]==b'WBL1'
    assert out.raw[86:90]==b"ENG1"
    auto_report.engine=struct.unpack_from(">3I",out.raw,90)
    auto_report.live=struct.unpack_from(">4I",out.raw,70)
    assert auto_report.live[0]==struct.unpack_from(">I",out.raw,22)[0]
    return struct.unpack_from(">11I",out.raw,22)
from tools.bench_status import wb_io,wb_pack
def wb_transfer(edit=None,revision=0):
    return wb_io(CylinderPort(),uid.hex(),edit,revision)
def reject_wb(edit,revision):
    try:wb_transfer(edit,revision)
    except ValueError:return
    raise AssertionError("Invalid WB write accepted")
notes.wb_boot()
assert wb_transfer()[2]["status"]==7
cal_wb=wb_pack(dict(map_av=1,lambda_av=2,map_rail=1,
    map_mv_pa=[[500,30000],[2500,130000],[4500,230000]],
    lambda_mv_milli=[[500,1250],[4500,850]]))
rev=wb_transfer()[0]
reject_wb(cal_wb,rev-1)
reject_wb(cal_wb[:5]+bytes(1)+cal_wb[6:],rev)
reject_wb(cal_wb[:20]+cal_wb[12:16]+cal_wb[24:],rev)
busy.value=1
reject_wb(cal_wb,rev)
busy.value=0
assert wb_transfer(cal_wb,rev)[:2]==(rev+1,cal_wb)
rev+=1
assert wb_transfer(cal_wb,rev)[:2]==(rev,cal_wb)
assert tm(2)==(rev,planes[2])
for j in range(34):
    planes[2]=plane(20,20,1100+j)
    assert tm(2,rev,planes[2])==(rev+1,planes[2])
    rev+=1
    assert wb_transfer()[:2]==(rev,cal_wb)
flag.value=1
reject_wb(cal_wb[:5]+bytes([2])+cal_wb[6:],rev)
flag.value=0
notes.note_reset()
notes.wb_boot()
assert wb_transfer()[:2]==(rev,cal_wb)
notes.restore_control_maps()
report=(c.c_uint32*26)()
report[0]=490;report[1]=3;report[7]=1500;report[8]=2500
notes.schedule_sample(report,500)
assert wb_transfer()[2]==dict(ms=490,status=0,map_kpa=80.0,lambda_value=1.05)
notes.observe_test(50,0,1)
assert auto_report()[1]==3
notes.observe_test(51,0,1)
assert auto_report()[1]==4 and auto_report.engine==(1000,0,11) and auto_report.live==(490,0,80000,1050)
for idx,val,reason in [(7,499,1),(8,4501,2),(6,1,1),(1,0,3),(8,0,2),(7,5000,1)]:
    prev=report[idx];report[idx]=val;report[0]+=1
    notes.schedule_sample(report,500)
    assert wb_transfer()[2]["status"]==reason
    assert auto_report()[1]==2
    assert auto_report.live[1:]==(reason,0 if reason&1 else 80000,0 if reason&2 else 1050)
    report[idx]=prev
notes.schedule_sample(report,800)
assert wb_transfer()[2]["status"]==3
assert auto_report()[1]==2 and auto_report.live[1:]==(3,0,0)
report[0]=490
notes.schedule_sample(report,500)
notes.tdc_select(key)
assert tdc_io()[1]==cal(900)
notes.fake_edge(4500,1,1)
cylinder_status(CylinderPort(),uid.hex(),cal(900),[1,3,4,2],4,None,stored)
assert auto_report()[1]==2
for flags,reason in [(19,0),(23,5),(27,6),(3,4),(18,4)]:
    report[0]+=1;notes.schedule_sample(report,500)
    if report[0]==491:
        notes.observe_test(550,0,1)
        assert auto_report()[1]==3
    notes.observe_test(60+report[0],0,1)
    notes.cycle_test(report[0],flags,1000,0)
    sample_at=auto_report()
    assert sample_at[1]==reason,sample_at
    if not reason:assert sample_at==(491,0,1000,80000,1050,1000,1000,8,2,1000,zlib.crc32(planes[0][:1768]))
notes.schedule_sample(report,800)
assert auto_report()[1]==2
notes.schedule_sample(report,500)
notes.observe_test(570,0,1)
for mode in (1,2,3,4,5):
    notes.cycle_test(report[0],19,1000,mode)
    assert auto_report()[1]==(5 if mode==5 else 4)
notes.cycle_test(489,19,1000,0)
assert auto_report()[1]==4
notes.cycle_test(report[0],19,0,0)
assert auto_report()[1]==8
notes.cycle_test(report[0],19,980,0)
assert auto_report()[1]==0 and auto_report()[6]==980
notes.observe_test(571,1,1)
assert auto_report()[1]==3
notes.observe_test(572,1,1)
assert auto_report()[1]==4
notes.observe_test(573,1,0)
assert auto_report()[1]==3
notes.observe_test(574,1,1)
notes.observe_test(575,1,1)
notes.cycle_test(report[0],19,1000,0)
assert auto_report()[1]==0
notes.fake_edge(4500,0,0)
assert auto_report()[1]==3
notes.note_reset()
assert auto_report()[1]==2
print("PASS: WB01 persistent calibration, ADC interpolation, stale, rail faults, power loss, map isolation, AutoTune cut, acceleration, sync and disconnect")

# Start from a clean journal for session-only edits.
notes.setup()
notes.note_reset()
def sync_table(cmd,i,revision,table,tag):
    result,out=exchange(frame(cmd+uid+struct.pack('<IB',revision,i)+table))
    assert result==2 and frame(out.raw[2:-4])==out.raw and out.raw[2:10]==tag,(cmd,out.raw[:12])
    if tag!=b'TNERROR1':assert out.raw[26]==i and out.raw[27:-4]==table
notes.tdc_select(key)
original=plane(4,4,950)
change=plane(4,4,1020)
assert tm(0,0,original)==(1,original)
busy.value=1
sync_table(b'TNSMSET1',0,0,change,b'TNERROR1')
sync_table(b'TNSMSET1',0,1,change,b'TNRMLIN1')
sync_table(b'TNSMSAV1',0,1,change,b'TNRMLIN1')
assert tm(0)==(1,original)
notes.note_reset()
busy.value=0
sync_table(b'TNSMSAV1',0,1,change,b'TNERROR1')
sync_table(b'TNSMSET1',0,1,change,b'TNRMLIN1')
sync_table(b'TNSMSAV1',0,1,original,b'TNERROR1')
sync_table(b'TNSMSAV1',0,1,change,b'TNTMLIN1')
notes.note_reset()
assert tm(0)==(2,change)
sync_table(b'TNSMSET1',0,2,change,b'TNTMLIN1')
assert tm(0)==(2,change)
print("PASS: staged map, stale revision, idle persistence, readback and disconnect")

for both in (False,True):
    notes.setup()
    notes.note_reset()
    notes.legacy_config(0,0)
    if both:notes.legacy_config(1,2)
    notes.wb_boot()
    notes.tdc_select(key)
    assert tdc_io()==(0,bytes(12))
    assert tm(0)==(0,bytes(2031))
    assert wb_transfer()[2]["status"]==7
    assert tdc_io(0,cal(900))==(1,cal(900))
    assert tm(0,1,original)==(2,original)
    notes.note_reset()
    assert tdc_io()==(2,cal(900))
    assert tm(0)==(2,original)
    assert notes.legacy_intact(0,0)
    if both:assert notes.legacy_intact(1,2)
notes.setup()
notes.note_reset()
for bank in range(2):
    for slot in range(64):notes.legacy_config(bank,slot)
notes.tdc_select(key)
tdc_io(0,cal(900),True)
assert all(notes.legacy_intact(b,i) for b in range(2) for i in range(64))
print("PASS: preserved legacy config, isolated TDC / WB / maps, full banks reject writes")

notes.setup()
notes.note_reset()
notes.wb_boot()
def esp(i,cmd=b'TNESGET1',rev=0,p=b'',tag=b'TNTMLIN1'):
    result,out=exchange(frame(cmd+uid+struct.pack('<IB',rev,i)+p.ljust(2031,bytes(1))))
    assert result==2 and frame(out.raw[2:-4])==out.raw and out.raw[2:10]==tag,(cmd,rev,out.raw[:12])
    if tag!=b'TNERROR1':
        assert out.raw[26]==i and not any(out.raw[283:-4])
        return struct.unpack_from('<I',out.raw,22)[0],out.raw[27:283]
def points(pin,x,y,z,w):
    return struct.pack('>BBHiiii',pin,2,0,x,y,z,w).ljust(60,bytes(1))
engine=b'ES01'+bytes([0,4,0,1,3,4,2]).ljust(64,bytes(1))+struct.pack('>II',2000,300)
es=engine+points(12,100,900,1100,-100)+points(13,100,600,1100,100)+points(3,500,0,4500,1000)
assert len(es)==256 and esp(3)==(0,bytes(256))
def stage(i,r,p):return esp(i,b'TNESSET1',r,p,b'TNRMLIN1')
def commit(i,r,p):return esp(i,b'TNESSAV1',r,p)
for off,val in [(5,13),(7,4),(136,12),(197,8),(196,13),(6,3)]:
    bad=bytearray(es);bad[off]=val
    esp(3,b'TNESSET1',0,bad,b'TNERROR1')
busy.value=1
esp(3,b'TNESSET1',0,es,b'TNERROR1')
busy.value=0
assert stage(3,0,es)==(0,es)
assert esp(3)==(0,bytes(256))
assert commit(3,0,es)==(1,es)
assert stage(4,1,cal_wb)==(1,cal_wb)
assert commit(4,1,cal_wb)==(2,cal_wb)
esp(3,b'TNESSET1',2,es[:196]+bytes([1])+es[197:],b'TNERROR1')
for i in range(3):assert tm(i,2+i,planes[i])==(3+i,planes[i])
notes.note_reset()
notes.wb_boot()
assert esp(3)==(5,es) and esp(4)==(5,cal_wb)
assert wb_transfer()[:2]==(5,cal_wb)
assert tm(0)==(5,planes[0])
report[0]=1000;report[1]=7|(1<<11)|(1<<12)
report[9]=2500;report[18]=600;report[19]=600
notes.schedule_sample(report,1001)
def readings():
    result,out=exchange(frame((b"TNATGET1"+uid).ljust(2056,bytes(1))))
    assert result==2 and out.raw[102:106]==b'ES01'
    return struct.unpack_from(">4i",out.raw,106)
assert readings()==(7,400,350,500),readings()
report[9]=100
notes.schedule_sample(report,1002)
assert readings()==(3,400,350,0)
notes.schedule_sample(report,1201)
assert readings()==(0,0,0,0)
print("PASS: ES01 geometry, CLT/IAT/TPS, WB01, reboot, invalid curves and shared maps")

def diag(op,mode=0,mask=1,fail=False):
    data=b'TNIOSIM1'+uid+struct.pack('>4BIHH',op,mode,4,10,mask,5000,3000)
    result,out=exchange(frame(data.ljust(2056,bytes(1))))
    assert result==2 and out.raw[2:10]==(b'TNERROR1' if fail else b'TNIORAM1'),out.raw[:26]
    return out.raw[22:25]
diag(1,1,3,True)
busy.value=1
diag(1,0,1,True)
busy.value=0
for mode in range(6):
    sim.value=0xffffff00
    assert diag(1,mode)[0]==1
    for j in range(1 if mode==1 else 10):
        sim.value=target.value
        notes.TIM2_IRQHandler()
        status=diag(0)
        slot=0 if mode<2 else ([0,2,3,1][j%4] if mode%2 else j%4)*2+int(mode<4)
        assert status[2]==slot and (target.value-sim.value)%2**32==(3000 if slot%2 else 5000)
        sim.value=target.value
        notes.TIM2_IRQHandler()
    assert diag(0)[:2]==bytes([2,j+1])
diag(1)
assert diag(2)[0]==0 and not notes.timed_busy()
print("PASS: six diagnostic sequences, dwell, order, wrap, busy and stop")

from tools.bench_status import output_check
flags,mv,pads=output_check(CylinderPort(),uid.hex())
assert not mv and pads==bytes([4])*24
report[1]|=1<<15
report[22]=12500
notes.schedule_sample(report,1001)
assert output_check(CylinderPort(),uid.hex())[1]==12500
for fault in range(5):
    report[6]=fault
    notes.schedule_sample(report,1001)
    result,out=exchange(frame((b'TNIOCHK1'+uid).ljust(2056,bytes(1))))
    assert out.raw[54:63]==b'PG01'+(12500).to_bytes(4,'big')+bytes([fault])
    assert int.from_bytes(out.raw[26:30],'big')==(0 if fault else 12500)
report[6]=0
notes.schedule_sample(report,1001)
report[2]|=1<<15
busy.value=1
assert output_check(CylinderPort(),uid.hex())[:2]==(1,0)
busy.value=0
print("PASS: observation only, all 24 pads, stale/missing supply, trigger activity")

def fixture(cmd=b'TNFXARM1',k=0,j=3,token=bytes(16),expected=b'TNERROR1'):
    req=cmd+uid+bytes([k,j])+b'NOLOAD07'+token
    result,out=exchange(frame(req.ljust(2056,bytes(1))))
    assert result==2 and out.raw[2:10]==expected,(out.raw[:32],expected)
    return out.raw[32:48]
hits=c.c_uint.in_dll(notes,'fixture_count')
fire=b'TNFXONE1'
fixture()
report[2]=0
report[22]=15000
notes.schedule_sample(report,1001)
fixture()
report[22]=12500
notes.schedule_sample(report,1001)
notes.fake_edge(0,0,0)
fixture()
notes.tdc_snapshot(None)
busy.value=1
fixture()
busy.value=0
fixture(k=24)
fixture(j=4)
fixture(fire)
token=fixture(expected=b'TNFXACK1')
fixture(fire,1,35,token)
fixture(fire,token=token)
token=fixture(expected=b'TNFXACK1')
tick+=32000
fixture(fire,token=token)
token=fixture(expected=b'TNFXACK1')
notes.note_reset()
fixture(fire,token=token)
assert hits.value==0
for k,j in [(0,3),(1,35),(23,25)]:
    tick+=44000
    token=fixture(k=k,j=j,expected=b'TNFXACK1')
    fixture(fire,k,j,token,b'TNFXEND1')
    assert c.c_uint.in_dll(notes,'fixture_slot').value==k
    fixture(fire,k,j,token)
    fixture()
assert hits.value==3
print("PASS: unloaded fixture gating, expiry, reset, replay, cooldown and channel binding")

def sequence(cmd,body,expected):
    result,out=exchange(frame((cmd+uid+b'NOLOAD07'+body).ljust(2056,bytes(1))))
    assert result==2 and out.raw[2:10]==expected,(out.raw[:32],expected)
    return out.raw[82:98]
def seqstart():
    return sequence(b'TNFXSEQ1',bytes([2,0,3,1,35]),b'TNFXRDY1')
def step(ticket,k,ok=False):
    return sequence(b'TNFXNXT1',bytes([k]).ljust(52,bytes(1))+ticket,b'TNFXRUN1' if ok else b'TNERROR1')
sequence(b'TNFXSEQ1',bytes([2,0,3,0,3]),b'TNERROR1')
ticket=seqstart()
tick+=44000
step(ticket,1)
step(ticket,0)
assert hits.value==3
ticket=seqstart()
for k in (0,1,0,1):
    tick+=44000
    ticket=step(ticket,k,True)
assert hits.value==7
step(ticket,0)
ticket=seqstart()
tick+=260000
step(ticket,0)
ticket=seqstart()
sequence(b'TNFXOFF1',b'',b'TNFXOFF1')
step(ticket,0)
ticket=seqstart()
notes.note_reset()
step(ticket,0)
assert hits.value==7
print('PASS: unloaded cyclic order, cooldown, expiry, cancellation and reset')

ticket=seqstart()
notes.fake_edge(0,0,0)
notes.tdc_snapshot(None)
tick+=44000
step(ticket,0)
assert hits.value==7
print('PASS: engine activity between unloaded steps invalidates session')

def ic_curve(a,b):
    return struct.pack('>5I',2,10000,a,14000,b).ljust(100,bytes(1))
ic=(b'IC01'+bytes([1,1,2,0])+struct.pack('>4I',480,300,12000,3300)+ic_curve(1200,600)+ic_curve(3200,2100)).ljust(256,bytes(1))
rev,blank_ic=esp(5)
assert not any(blank_ic)
for off,val in [(5,0),(6,13),(28,255),(128,0xff),(132,255),(225,1)]:
    esp(5,b'TNESSET1',rev,ic[:off]+bytes([val])+ic[off+1:],b'TNERROR1')
busy.value=1
esp(5,b'TNESSET1',rev,ic,b'TNERROR1')
busy.value=0
assert stage(5,rev,ic)==(rev,ic)
assert commit(5,rev,ic)==(rev+1,ic)
notes.note_reset()
notes.wb_boot()
assert esp(5)==(rev+1,ic) and esp(3)[1]==es and esp(4)[1]==cal_wb
plan_ic=c.create_string_buffer(40)
assert notes.ic_resolve(plan_ic,12000)
assert struct.unpack_from('>4I',plan_ic.raw,16)==(480,0,900,2650)
assert not notes.ic_resolve(plan_ic,9999)
assert not notes.ic_resolve(plan_ic,14001)
assert tm(1,rev+1,planes[1])==(rev+1,planes[1])
assert esp(5)[1]==ic
print("PASS: injector and coil IC01, voltage resolution, flash and profile isolation")
