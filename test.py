import ctypes as c
import pathlib, subprocess, struct, zlib
subprocess.run(["cc","-Wall","-Wextra","-Werror","-fPIC","-shared","src/identity.c","-o","identity.so"],check=True)
lib=c.CDLL(str(pathlib.Path("identity.so").resolve()))
state=c.create_string_buffer(64)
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
body=bytes([0])+b"TUNUINO"+bytes([1,1,1,0,7,0,1,3])+b'TN01'+uid
expected=frame(body)
for i in range(len(request)):
    bad=bytearray(request)
    bad[i]^=1
    assert not feed(bad)
assert not feed(frame(b"UNKNOWN?")+request[:5])
assert feed(request[5:]+request)==[expected,expected]
print("PASS: framed Tunuino identity, CRC32, UID, noise, fragmentation and consecutive packets")

subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror","-Isrc","tests/status.c","src/identity.c","-o","test-status"],check=True)
subprocess.run(["./test-status"],check=True)

info=frame(b"TNINFO01")
assert not feed(info[:-1]+bytes([info[-1]^1]))
assert feed(info+request)==[frame(b"TNINFO01"+bytes(6)+bytes([3])+bytes(5)+uid),expected]
print("PASS: metadata framing, integrity and legacy request recovery")
